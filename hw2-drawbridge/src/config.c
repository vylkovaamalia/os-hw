#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

Config cfg = {
    .lambda = {0.5, 0.1, 0.1}, .car_cap = 32, .ship_cap = 16,
    .car_cross = 2, .ship_pass = 3, .close = 1, .open = 1,
    .raise_time = 4, .lower = 4, .car_wait = 60, .ship_wait = 60,
    .prob_car = 0.05, .prob_ship = 0.1, .max_group = 5,
    .max_served = 50, .seed = 1
};

static void invalid(const char *s) {
    fprintf(stderr, "Некорректный параметр %s. См. --help\n", s);
    exit(2);
}

static double number(const char *s, double max, bool integer) {
    char *end;
    double x = strtod(s, &end);
    if (!*s || *end || !isfinite(x) || x < 0 || x > max ||
        (integer && (int)x != x)) invalid(s);
    return x;
}

static void set_option(const char *key, const char *v) {
    if (!strcmp(key, "--car-lambda")) cfg.lambda[CAR] = number(v, 1000, false);
    else if (!strcmp(key, "--ship-lambda-up")) cfg.lambda[UP] = number(v, 1000, false);
    else if (!strcmp(key, "--ship-lambda-down")) cfg.lambda[DOWN] = number(v, 1000, false);
    else if (!strcmp(key, "--car-cap")) cfg.car_cap = number(v, CAP, true);
    else if (!strcmp(key, "--ship-cap")) cfg.ship_cap = number(v, CAP, true);
    else if (!strcmp(key, "--max-group")) cfg.max_group = number(v, CAP, true);
    else if (!strcmp(key, "--car-cross")) cfg.car_cross = number(v, 86400, false);
    else if (!strcmp(key, "--ship-pass")) cfg.ship_pass = number(v, 86400, false);
    else if (!strcmp(key, "--barrier-close")) cfg.close = number(v, 86400, false);
    else if (!strcmp(key, "--barrier-open")) cfg.open = number(v, 86400, false);
    else if (!strcmp(key, "--raise")) cfg.raise_time = number(v, 86400, false);
    else if (!strcmp(key, "--lower")) cfg.lower = number(v, 86400, false);
    else if (!strcmp(key, "--max-car-wait")) cfg.car_wait = number(v, 86400, false);
    else if (!strcmp(key, "--max-ship-wait")) cfg.ship_wait = number(v, 86400, false);
    else if (!strcmp(key, "--prio-prob-car")) cfg.prob_car = number(v, 1, false);
    else if (!strcmp(key, "--prio-prob-ship")) cfg.prob_ship = number(v, 1, false);
    else if (!strcmp(key, "--max-served")) cfg.max_served = number(v, 100000000, true);
    else if (!strcmp(key, "--shift-end")) cfg.shift_end = number(v, 86400, false);
    else if (!strcmp(key, "--seed")) cfg.seed = number(v, 2147483647, true);
    else if (!strcmp(key, "--group-strategy")) {
        if (!strcmp(v, "priority")) cfg.priority = true;
        else if (!strcmp(v, "fifo")) cfg.priority = false;
        else invalid(v);
    } else invalid(key);
}

void config_parse(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        char *key = argv[i], *value = strchr(key, '=');
        if (!strcmp(key, "--help")) {
            puts("bridge [--option=value]\n"
                 "--car-lambda --ship-lambda-up --ship-lambda-down\n"
                 "--car-cap --ship-cap --max-group (1..64)\n"
                 "--car-cross --ship-pass --barrier-close --barrier-open --raise --lower\n"
                 "--max-car-wait --max-ship-wait --prio-prob-car --prio-prob-ship\n"
                 "--group-strategy=fifo|priority --max-served --shift-end --seed");
            exit(0);
        }
        if (value) *value++ = 0;
        else if (++i < argc) value = argv[i];
        else invalid(key);
        set_option(key, value);
    }
    if (!cfg.car_cap || !cfg.ship_cap || !cfg.max_group) invalid("capacity");
    if (!cfg.shift_end && !cfg.lambda[0] && !cfg.lambda[1] && !cfg.lambda[2])
        invalid("нет потоков транспорта, укажите --shift-end");
}
