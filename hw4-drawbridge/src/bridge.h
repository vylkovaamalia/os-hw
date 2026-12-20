#ifndef BRIDGE_H
#define BRIDGE_H
#include "net.h"

enum { CAR, UP, DOWN, OBSERVER };
typedef enum { ROAD_OPEN, CLOSING, CLEARING, RAISING, SHIPS_PASSING,
               LOWERING, OPENING } State;

typedef struct {
    double car_time, ship_time, close_time, open_time, raise_time, lower_time;
    double car_wait, ship_wait, shift_end;
    int car_cap, ship_cap, group_size, priority, max_served, verbose;
} Config;

typedef struct {
    unsigned id;
    int role, priority;
    double arrival;
} Transport;

typedef struct {
    State state;
    Transport queue[768], group[256], active;
    int count[3], size, first, end, served[3], rejected[3];
    unsigned next_id;
    double finish, operation_end;
    int car_turn;
} Bridge;

extern Config cfg;
extern Bridge bridge;
extern const char *roles[], *states[];
void configure(int argc, char **argv);
void event(int role, const char *fmt, ...);
void enqueue(int role, int priority);
void review(void);
int total(void);
void summary(void);
#endif
