#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    int members;
    int pieces;
    int delay_min_ms;
    int delay_max_ms;
    int wins_required;
} Config;

int load_config(const char *filename, Config *config);
void print_config(const Config *config);

#endif
