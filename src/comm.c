#include <unistd.h>
#include <errno.h>
#include "comm.h"

int send_piece(int fd, int piece_id) {
    ssize_t bytes_written;

    do {
        bytes_written = write(fd, &piece_id, sizeof(int));
    } while (bytes_written == -1 && errno == EINTR);

    return bytes_written == sizeof(int) ? 0 : -1;
}

int receive_piece(int fd, int *piece_id) {
    ssize_t bytes_read;

    do {
        bytes_read = read(fd, piece_id, sizeof(int));
    } while (bytes_read == -1 && errno == EINTR);

    if (bytes_read == 0)
        return 0;

    return bytes_read == sizeof(int) ? 1 : -1;
}

int send_graphics_event(int fd, int team, int type, int value) {
    if (fd < 0)
        return -1;

    GraphicsEvent event;

    event.team = team;
    event.type = type;
    event.value = value;

    ssize_t bytes_written;

    do {
        bytes_written = write(fd, &event, sizeof(GraphicsEvent));
    } while (bytes_written == -1 && errno == EINTR);

    return bytes_written == sizeof(GraphicsEvent) ? 0 : -1;
}