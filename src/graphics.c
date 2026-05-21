#include <stdio.h>
#include <GL/glut.h>
#include "graphics.h"
#include <math.h>

static Config g_config;

static int team_position[2] = {0, 0};
static int team_progress[2] = {0, 0};
static int score_a = 0;
static int score_b = 0;
static int current_round = 1;
static int final_winner = -1;
static int reject_flash[2] = {0, 0};
static int rejected_count[2] = {0, 0};

void graphics_set_reject_flash(int team) {
    if (team >= 0 && team < 2) {
        reject_flash[team] = 20;
        rejected_count[team]++;
        glutPostRedisplay();
    }
}

void graphics_set_idle_callback(void (*callback)(void)) {
    glutIdleFunc(callback);
}

static void draw_text(float x, float y, const char *text) {
    glRasterPos2f(x, y);

    for (int i = 0; text[i] != '\0'; i++) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, text[i]);
    }
}

static void draw_team(int team, float y) {
    float start_x = -0.8f;
    float spacing = 1.6f / (g_config.members - 1);

    if (team == 0)
        glColor3f(0.1f, 0.3f, 1.0f);
    else
        glColor3f(1.0f, 0.2f, 0.2f);

    glLineWidth(4);

    glBegin(GL_LINES);
    glVertex2f(start_x, y);
    glVertex2f(start_x + spacing * (g_config.members - 1), y);
    glEnd();

    for (int i = 0; i < g_config.members; i++) {
        float x = start_x + spacing * i;

        glBegin(GL_QUADS);
        glVertex2f(x - 0.035f, y - 0.035f);
        glVertex2f(x + 0.035f, y - 0.035f);
        glVertex2f(x + 0.035f, y + 0.035f);
        glVertex2f(x - 0.035f, y + 0.035f);
        glEnd();
    }

    float piece_x = start_x + spacing * team_position[team];

    glColor3f(0.0f, 0.8f, 0.0f);
    glBegin(GL_POLYGON);
    for (int i = 0; i < 40; i++) {
        float angle = 2.0f * 3.14159f * i / 40;
        glVertex2f(piece_x + 0.04f * cos(angle), y + 0.11f + 0.04f * sin(angle));
    }
    glEnd();

    char label[100];

    snprintf(label, sizeof(label),
            "Team %c: accepted %d / %d | rejected %d",
            team == 0 ? 'A' : 'B',
            team_progress[team],
            g_config.pieces,
            rejected_count[team]);

    glColor3f(1, 1, 1);
    draw_text(-0.9f, y + 0.18f, label);
}

static void display(void) {
    glClear(GL_COLOR_BUFFER_BIT);

    char title[150];

    glColor3f(1, 1, 1);

    snprintf(title, sizeof(title),
             "Round %d | Team A wins: %d | Team B wins: %d",
             current_round, score_a, score_b);

    draw_text(-0.65f, 0.88f, title);

    draw_team(0, 0.35f);
    draw_team(1, -0.35f);

    if (final_winner != -1) {
        char winner_text[80];

        snprintf(winner_text, sizeof(winner_text),
                 "FINAL WINNER: TEAM %c",
                 final_winner == 0 ? 'A' : 'B');

        glColor3f(0, 1, 0);
        draw_text(-0.35f, 0.0f, winner_text);
    }
        if (reject_flash[0] > 0) {
        glColor3f(1, 0, 0);
        draw_text(-0.9f, 0.1f, "Team A rejected wrong piece");
        reject_flash[0]--;
    }

    if (reject_flash[1] > 0) {
        glColor3f(1, 0, 0);
        draw_text(-0.9f, -0.1f, "Team B rejected wrong piece");
        reject_flash[1]--;
    }

    glutSwapBuffers();
}

void graphics_init(int argc, char **argv, const Config *config) {
    g_config = *config;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(900, 600);
    glutCreateWindow("Home Furnishing Competition");

    glClearColor(0.05f, 0.05f, 0.08f, 1.0f);

    glutDisplayFunc(display);
}

void graphics_loop(void) {
    glutMainLoop();
}

void graphics_set_team_position(int team, int member) {
    team_position[team] = member;
    glutPostRedisplay();
}

void graphics_set_team_progress(int team, int accepted) {
    team_progress[team] = accepted;
    glutPostRedisplay();
}

void graphics_set_scores(int team_a_score, int team_b_score) {
    score_a = team_a_score;
    score_b = team_b_score;
    glutPostRedisplay();
}

void graphics_set_round(int round) {
    current_round = round;
    team_position[0] = 0;
    team_position[1] = 0;
    team_progress[0] = 0;
    team_progress[1] = 0;
    rejected_count[0] = 0;
    rejected_count[1] = 0;
    reject_flash[0] = 0;
    reject_flash[1] = 0;
    glutPostRedisplay();
}

void graphics_set_final_winner(int winner) {
    final_winner = winner;
    glutPostRedisplay();
}