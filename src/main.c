#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <fcntl.h>

#include "config.h"
#include "member.h"
#include "comm.h"
#include "graphics.h"

typedef struct {
    pid_t *pids;
    int (*forward)[2];
    int (*backward)[2];
    int result_pipe[2];
    int members;
} TeamRuntime;

static int g_event_read_fd = -1;
static pid_t g_sim_pid = -1;
static int g_team_a_score = 0;
static int g_team_b_score = 0;
static int g_round = 1;

static void close_fd_if_valid(int fd) {
    if (fd >= 0) {
        close(fd);
    }
}

static MemberPipes assign_member_pipes(TeamRuntime *team, int member_id) {
    MemberPipes pipes;

    pipes.forward_read = -1;
    pipes.forward_write = -1;
    pipes.backward_read = -1;
    pipes.backward_write = -1;
    pipes.result_write = -1;
    pipes.event_write = -1;

    if (member_id == 0) {
        pipes.forward_write = team->forward[0][1];
        pipes.backward_read = team->backward[0][0];
    } else if (member_id == team->members - 1) {
        pipes.forward_read = team->forward[member_id - 1][0];
        pipes.backward_write = team->backward[member_id - 1][1];
        pipes.result_write = team->result_pipe[1];
    } else {
        pipes.forward_read = team->forward[member_id - 1][0];
        pipes.forward_write = team->forward[member_id][1];

        pipes.backward_read = team->backward[member_id][0];
        pipes.backward_write = team->backward[member_id - 1][1];
    }

    return pipes;
}

static void close_unused_child_pipes(TeamRuntime *team, MemberPipes keep) {
    for (int i = 0; i < team->members - 1; i++) {
        if (team->forward[i][0] != keep.forward_read)
            close(team->forward[i][0]);

        if (team->forward[i][1] != keep.forward_write)
            close(team->forward[i][1]);

        if (team->backward[i][0] != keep.backward_read)
            close(team->backward[i][0]);

        if (team->backward[i][1] != keep.backward_write)
            close(team->backward[i][1]);
    }
}

static void close_parent_team_pipes(TeamRuntime *team) {
    for (int i = 0; i < team->members - 1; i++) {
        close(team->forward[i][0]);
        close(team->forward[i][1]);
        close(team->backward[i][0]);
        close(team->backward[i][1]);
    }

    close(team->result_pipe[1]);
}

static int start_team(TeamRuntime *team, TeamId team_id, const Config *config, int event_write_fd) {
    team->members = config->members;

    team->pids = calloc(config->members, sizeof(pid_t));
    team->forward = malloc((config->members - 1) * sizeof(int[2]));
    team->backward = malloc((config->members - 1) * sizeof(int[2]));

    if (!team->pids || !team->forward || !team->backward) {
        perror("malloc/calloc failed");
        return -1;
    }

    for (int i = 0; i < config->members - 1; i++) {
        if (pipe(team->forward[i]) == -1) {
            perror("forward pipe failed");
            return -1;
        }

        if (pipe(team->backward[i]) == -1) {
            perror("backward pipe failed");
            return -1;
        }
    }

    if (pipe(team->result_pipe) == -1) {
        perror("result pipe failed");
        return -1;
    }

    for (int i = 0; i < config->members; i++) {
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork failed");
            return -1;
        }

        if (pid == 0) {
            MemberPipes pipes = assign_member_pipes(team, i);
            pipes.event_write = event_write_fd;

            close(team->result_pipe[0]);

            if (i != config->members - 1) {
                close(team->result_pipe[1]);
            }

            close_unused_child_pipes(team, pipes);

            run_member(i, team_id, config, pipes);

            close_fd_if_valid(pipes.forward_read);
            close_fd_if_valid(pipes.forward_write);
            close_fd_if_valid(pipes.backward_read);
            close_fd_if_valid(pipes.backward_write);
            close_fd_if_valid(pipes.result_write);
            close_fd_if_valid(pipes.event_write);

            exit(0);
        }

        team->pids[i] = pid;
    }

    close_parent_team_pipes(team);

    return 0;
}

static void stop_team(TeamRuntime *team) {
    for (int i = 0; i < team->members; i++) {
        if (team->pids[i] > 0) {
            kill(team->pids[i], SIGUSR1);
        }
    }

    usleep(100000);

    for (int i = 0; i < team->members; i++) {
        if (team->pids[i] > 0) {
            kill(team->pids[i], SIGTERM);
        }
    }

    for (int i = 0; i < team->members; i++) {
        if (team->pids[i] > 0) {
            waitpid(team->pids[i], NULL, 0);
        }
    }

    close_fd_if_valid(team->result_pipe[0]);

    free(team->pids);
    free(team->forward);
    free(team->backward);

    team->pids = NULL;
    team->forward = NULL;
    team->backward = NULL;
}

static int wait_for_round_winner(TeamRuntime *team_a, TeamRuntime *team_b) {
    fd_set readfds;

    int fd_a = team_a->result_pipe[0];
    int fd_b = team_b->result_pipe[0];

    int max_fd = fd_a > fd_b ? fd_a : fd_b;

    while (1) {
        FD_ZERO(&readfds);
        FD_SET(fd_a, &readfds);
        FD_SET(fd_b, &readfds);

        if (select(max_fd + 1, &readfds, NULL, NULL, NULL) == -1) {
            perror("select failed");
            return -1;
        }

        if (FD_ISSET(fd_a, &readfds)) {
            int winner;
            if (receive_piece(fd_a, &winner) == 1) {
                return winner;
            }
        }

        if (FD_ISSET(fd_b, &readfds)) {
            int winner;
            if (receive_piece(fd_b, &winner) == 1) {
                return winner;
            }
        }
    }
}


static void run_simulation(const Config *config, int event_write_fd) {
    int team_a_wins = 0;
    int team_b_wins = 0;
    int round = 1;

    while (team_a_wins < config->wins_required &&
           team_b_wins < config->wins_required) {

        send_graphics_event(event_write_fd, -1, GRAPHICS_EVENT_ROUND, round);
        send_graphics_event(event_write_fd, TEAM_A, GRAPHICS_EVENT_PROGRESS, 0);
        send_graphics_event(event_write_fd, TEAM_B, GRAPHICS_EVENT_PROGRESS, 0);
        send_graphics_event(event_write_fd, TEAM_A, GRAPHICS_EVENT_POSITION, 0);
        send_graphics_event(event_write_fd, TEAM_B, GRAPHICS_EVENT_POSITION, 0);

        TeamRuntime team_a = {0};
        TeamRuntime team_b = {0};

        if (start_team(&team_a, TEAM_A, config, event_write_fd) != 0) {
            exit(1);
        }

        if (start_team(&team_b, TEAM_B, config, event_write_fd) != 0) {
            stop_team(&team_a);
            exit(1);
        }

        int winner = wait_for_round_winner(&team_a, &team_b);

        if (winner == TEAM_A) {
            team_a_wins++;
        } else if (winner == TEAM_B) {
            team_b_wins++;
        }

        send_graphics_event(event_write_fd, -1, GRAPHICS_EVENT_SCORE_A, team_a_wins);
        send_graphics_event(event_write_fd, -1, GRAPHICS_EVENT_SCORE_B, team_b_wins);

        stop_team(&team_a);
        stop_team(&team_b);

        round++;
        usleep(500000);
    }

    if (team_a_wins >= config->wins_required) {
        send_graphics_event(event_write_fd, TEAM_A, GRAPHICS_EVENT_FINAL_WINNER, TEAM_A);
    } else {
        send_graphics_event(event_write_fd, TEAM_B, GRAPHICS_EVENT_FINAL_WINNER, TEAM_B);
    }

    close(event_write_fd);
    exit(0);
}

static void graphics_idle_callback(void) {
    GraphicsEvent event;

    while (read(g_event_read_fd, &event, sizeof(GraphicsEvent)) == sizeof(GraphicsEvent)) {
        if (event.type == GRAPHICS_EVENT_POSITION) {
            graphics_set_team_position(event.team, event.value);
        } else if (event.type == GRAPHICS_EVENT_PROGRESS) {
            graphics_set_team_progress(event.team, event.value);
        } else if (event.type == GRAPHICS_EVENT_SCORE_A) {
            g_team_a_score = event.value;
            graphics_set_scores(g_team_a_score, g_team_b_score);
        } else if (event.type == GRAPHICS_EVENT_SCORE_B) {
            g_team_b_score = event.value;
            graphics_set_scores(g_team_a_score, g_team_b_score);
        } else if (event.type == GRAPHICS_EVENT_ROUND) {
            g_round = event.value;
            graphics_set_round(g_round);
        } else if (event.type == GRAPHICS_EVENT_FINAL_WINNER) {
            graphics_set_final_winner(event.value);
        }
        else if (event.type == GRAPHICS_EVENT_REJECT) {
            graphics_set_reject_flash(event.team);
        }
    }
}

int main(int argc, char *argv[]) {
    Config config;

    if (argc < 2) {
        printf("Usage: %s config.txt\n", argv[0]);
        return 1;
    }

    if (load_config(argv[1], &config) != 0) {
        printf("Failed to load config file\n");
        return 1;
    }

    print_config(&config);

    int event_pipe[2];

    if (pipe(event_pipe) == -1) {
        perror("event pipe failed");
        return 1;
    }

    g_event_read_fd = event_pipe[0];

    int flags = fcntl(g_event_read_fd, F_GETFL, 0);
    fcntl(g_event_read_fd, F_SETFL, flags | O_NONBLOCK);

    

    g_sim_pid = fork();

    if (g_sim_pid < 0) {
        perror("fork simulation failed");
        return 1;
    }

    if (g_sim_pid == 0) {
        close(event_pipe[0]);
        run_simulation(&config, event_pipe[1]);
        exit(0);
    }

    close(event_pipe[1]);
    
    graphics_init(argc, argv, &config);

    graphics_set_scores(0, 0);
    graphics_set_round(1);

    graphics_set_idle_callback(graphics_idle_callback);

    graphics_loop();

    kill(g_sim_pid, SIGTERM);
    waitpid(g_sim_pid, NULL, 0);

    return 0;
}