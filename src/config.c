#include <stdio.h>
#include <string.h>
#include "config.h"

int load_config(const char *filename, Config *config) {
    FILE *file = fopen(filename, "r");

    if (file == NULL) {
        perror("Failed to open config file");
        return -1;
    }

    config->members = 0;
    config->pieces = 0;
    config->delay_min_ms = 0;
    config->delay_max_ms = 0;
    config->wins_required = 0;

    char line[100];
    char key[50];
    int value;

    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%49[^=]=%d", key, &value) == 2) {
            if (strcmp(key, "members") == 0) {
                config->members = value;
            } else if (strcmp(key, "pieces") == 0) {
                config->pieces = value;
            } else if (strcmp(key, "delay_min") == 0) {
                config->delay_min_ms = value;
            } else if (strcmp(key, "delay_max") == 0) {
                config->delay_max_ms = value;
            } else if (strcmp(key, "wins") == 0) {
                config->wins_required = value;
            }
        }
    }

    fclose(file);

    if (config->members < 2) {
        printf("Error: members must be at least 2\n");
        return -1;
    }

    if (config->pieces < 1) {
        printf("Error: pieces must be at least 1\n");
        return -1;
    }

    if (config->delay_min_ms < 0 || config->delay_max_ms < config->delay_min_ms) {
        printf("Error: invalid delay range\n");
        return -1;
    }

    if (config->wins_required < 1) {
        printf("Error: wins must be at least 1\n");
        return -1;
    }

    return 0;
}

void print_config(const Config *config) {
    printf("Members: %d\n", config->members);
    printf("Pieces: %d\n", config->pieces);
    printf("Delay min: %d ms\n", config->delay_min_ms);
    printf("Delay max: %d ms\n", config->delay_max_ms);
    printf("Wins required: %d\n", config->wins_required);
}