#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "config.h"

void graphics_init(int argc, char **argv, const Config *config);
void graphics_loop(void);

void graphics_set_team_position(int team, int member);
void graphics_set_team_progress(int team, int accepted);
void graphics_set_scores(int team_a_score, int team_b_score);
void graphics_set_round(int round);
void graphics_set_final_winner(int winner);
void graphics_set_reject_flash(int team);
void graphics_set_idle_callback(void (*callback)(void));

#endif