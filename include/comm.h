#ifndef COMM_H
#define COMM_H

typedef struct {
    int forward_read;
    int forward_write;
    int backward_read;
    int backward_write;
    int result_write;
    int event_write;
} MemberPipes;

typedef struct {
    int team;
    int type;
    int value;
} GraphicsEvent;

#define GRAPHICS_EVENT_POSITION 1
#define GRAPHICS_EVENT_PROGRESS 2
#define GRAPHICS_EVENT_FINAL_WINNER 3
#define GRAPHICS_EVENT_SCORE_A 4
#define GRAPHICS_EVENT_SCORE_B 5
#define GRAPHICS_EVENT_ROUND 6
#define GRAPHICS_EVENT_REJECT 7

int send_piece(int fd, int piece_id);
int receive_piece(int fd, int *piece_id);
int send_graphics_event(int fd, int team, int type, int value);

#endif