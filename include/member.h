#ifndef MEMBER_H
#define MEMBER_H

#include "config.h"
#include "comm.h"

typedef enum {
    TEAM_A = 0,
    TEAM_B = 1
} TeamId;

void setup_member_signals(void);

void run_member(int member_id, TeamId team_id, const Config *config, MemberPipes pipes);

#endif