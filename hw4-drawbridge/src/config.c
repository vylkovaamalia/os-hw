#include "bridge.h"

Config cfg = {
    .car_time = .5, .ship_time = 1, .close_time = .5, .open_time = .5,
    .raise_time = 1, .lower_time = 1, .car_wait = 5, .ship_wait = 4,
    .car_cap = 32, .ship_cap = 16, .group_size = 3, .priority = 1
};

void configure(int argc, char **argv) {
    if (argc < 3 || argc % 2 == 0) {
        fprintf(stderr, "server IP PORT [--параметр значение ...]\n");
        exit(2);
    }
    for (int i = 3; i < argc; i += 2) {
        char *key = argv[i], *v = argv[i + 1];
        if (!strcmp(key, "--strategy")) {
            if (!strcmp(v, "priority")) cfg.priority = 1;
            else if (!strcmp(v, "fifo")) cfg.priority = 0;
            else exit(2);
        } else if (!strcmp(key, "--car-cap")) cfg.car_cap = number(v, 1, 256, 1);
        else if (!strcmp(key, "--ship-cap")) cfg.ship_cap = number(v, 1, 256, 1);
        else if (!strcmp(key, "--group-size")) cfg.group_size = number(v, 1, 256, 1);
        else if (!strcmp(key, "--verbose")) cfg.verbose = number(v, 0, 1, 1);
        else if (!strcmp(key, "--max-served")) cfg.max_served = number(v, 0, 1000000000, 1);
        else if (!strcmp(key, "--shift-end")) cfg.shift_end = number(v, 0, 86400, 0);
        else if (!strcmp(key, "--car-time")) cfg.car_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--ship-time")) cfg.ship_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--close-time")) cfg.close_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--open-time")) cfg.open_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--raise-time")) cfg.raise_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--lower-time")) cfg.lower_time = number(v, .001, 3600, 0);
        else if (!strcmp(key, "--car-wait")) cfg.car_wait = number(v, 0, 86400, 0);
        else if (!strcmp(key, "--ship-wait")) cfg.ship_wait = number(v, 0, 86400, 0);
        else {
            fprintf(stderr, "Неизвестный параметр: %s\n", key);
            exit(2);
        }
    }
}
