#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include "member.h"

static volatile sig_atomic_t running = 1;

static void signal_handler(int sig) {
    if (sig == SIGTERM || sig == SIGUSR1 || sig == SIGUSR2) {
        running = 0;
    }
}

void setup_member_signals(void) {
    struct sigaction sa;

    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);
}

static void random_delay(const Config *config, int *fatigue) {
    int range = config->delay_max_ms - config->delay_min_ms + 1;
    int delay = config->delay_min_ms;

    if (range > 0) {
        delay += rand() % range;
    }

    delay += *fatigue;
    (*fatigue)++;

    usleep(delay * 1000);
}

static void clear_array(int *array, int size) {
#pragma omp parallel for
    for (int i = 0; i < size; i++) {
        array[i] = 0;
    }
}

static int choose_random_piece(int *placed, int *blocked, int pieces) {
    int available_count = 0;

    for (int i = 1; i <= pieces; i++) {
        if (!placed[i] && !blocked[i]) {
            available_count++;
        }
    }

    if (available_count == 0) {
        clear_array(blocked, pieces + 1);

        for (int i = 1; i <= pieces; i++) {
            if (!placed[i]) {
                available_count++;
            }
        }
    }

    if (available_count == 0) {
        return -1;
    }

    int choice = rand() % available_count;

    for (int i = 1; i <= pieces; i++) {
        if (!placed[i] && !blocked[i]) {
            if (choice == 0) {
                return i;
            }
            choice--;
        }
    }

    return -1;
}

static void run_source_member(TeamId team_id, const Config *config, MemberPipes pipes) {
    int *placed = malloc((config->pieces + 1) * sizeof(int));
    int *blocked = malloc((config->pieces + 1) * sizeof(int));

    if (!placed || !blocked) {
        free(placed);
        free(blocked);
        return;
    }

    clear_array(placed, config->pieces + 1);
    clear_array(blocked, config->pieces + 1);

    int placed_count = 0;
    int fatigue = 0;

    while (running && placed_count < config->pieces) {
        int piece = choose_random_piece(placed, blocked, config->pieces);

        if (piece == -1) {
            break;
        }

        send_graphics_event(pipes.event_write, team_id, GRAPHICS_EVENT_POSITION, 0);

        random_delay(config, &fatigue);

        if (send_piece(pipes.forward_write, piece) == -1) {
            break;
        }

        int reply;
        int status = receive_piece(pipes.backward_read, &reply);

        if (status <= 0) {
            break;
        }

        if (reply < 0) {
            int accepted_piece = -reply;

            if (!placed[accepted_piece]) {
                placed[accepted_piece] = 1;
                placed_count++;
            }

            clear_array(blocked, config->pieces + 1);
        } else {
            blocked[reply] = 1;
            send_graphics_event(pipes.event_write, team_id, GRAPHICS_EVENT_REJECT, reply);
        }
    }

    free(placed);
    free(blocked);
}

static void run_middle_member(int member_id, TeamId team_id, const Config *config, MemberPipes pipes) {
    int fatigue = 0;

    while (running) {
        int piece;

        int status = receive_piece(pipes.forward_read, &piece);
        if (status <= 0) break;

        send_graphics_event(pipes.event_write, team_id, GRAPHICS_EVENT_POSITION, member_id);

        random_delay(config, &fatigue);

        if (send_piece(pipes.forward_write, piece) == -1) break;

        status = receive_piece(pipes.backward_read, &piece);
        if (status <= 0) break;

        send_graphics_event(pipes.event_write, team_id, GRAPHICS_EVENT_POSITION, member_id);

        random_delay(config, &fatigue);

        if (send_piece(pipes.backward_write, piece) == -1) break;
    }
}

static void run_sink_member(TeamId team_id, const Config *config, MemberPipes pipes) {
    int expected = 1;
    int accepted = 0;
    int fatigue = 0;

    while (running && accepted < config->pieces) {
        int piece;

        int status = receive_piece(pipes.forward_read, &piece);
        if (status <= 0) break;

        send_graphics_event(pipes.event_write, team_id,
                            GRAPHICS_EVENT_POSITION,
                            config->members - 1);

        random_delay(config, &fatigue);

        if (piece == expected) {
            accepted++;
            expected++;

            send_graphics_event(pipes.event_write, team_id,
                                GRAPHICS_EVENT_PROGRESS,
                                accepted);

            send_piece(pipes.backward_write, -piece);
        } else {
            send_graphics_event(pipes.event_write, team_id,
                                GRAPHICS_EVENT_REJECT,
                                piece);

            send_piece(pipes.backward_write, piece);
        }
    }

    if (accepted == config->pieces) {
        int winner = team_id;

        send_piece(pipes.result_write, winner);

        send_graphics_event(pipes.event_write, team_id,
                            GRAPHICS_EVENT_FINAL_WINNER,
                            team_id);

        while (running) {
            pause();
        }
    }
}

void run_member(int member_id, TeamId team_id, const Config *config, MemberPipes pipes) {
    srand(time(NULL) ^ getpid());

    setup_member_signals();

    if (member_id == 0) {
        run_source_member(team_id, config, pipes);
    } else if (member_id == config->members - 1) {
        run_sink_member(team_id, config, pipes);
    } else {
        run_middle_member(member_id, team_id, config, pipes);
    }
}