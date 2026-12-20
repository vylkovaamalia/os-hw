#ifndef SIM_H
#define SIM_H

#include <pthread.h>
#include <stdbool.h>
#include <semaphore.h>

#define CAP 64
/* Три очереди, группа и один участник в движении. */
#define MAX_THREADS (4 * CAP + 1)

typedef enum { CAR, UP, DOWN } Kind;
typedef enum { ROAD_OPEN, CLOSING, CLEARING, RAISING, SHIPS_PASSING,
               LOWERING, OPENING } State;

typedef struct {
    double lambda[3], car_cross, ship_pass, close, open, raise_time, lower;
    double car_wait, ship_wait, prob_car, prob_ship, shift_end;
    int car_cap, ship_cap, max_group, max_served, seed;
    bool priority;
} Config;

typedef struct {
#ifdef USE_COND
    pthread_cond_t cond;
#else
    sem_t sem;
#endif
    bool ready;
} Event;

typedef struct {
    pthread_t thread;
    Event permit;
    bool created, used;
    Kind kind;
    int id;
    bool priority;
    double arrival;
} Transport;

typedef struct {
    State state;
    Transport *queue[3 * CAP], *group[CAP], *active;
    int size, count[3], first, end;
    int served[3], rejected[3], next_id;
    bool car_turn, moving, stop, failed;
    Event changed, command;
} Bridge;

extern Config cfg;
extern Bridge bridge;
extern Transport slots[MAX_THREADS];
extern pthread_mutex_t mutex;
extern const char *names[];

void config_parse(int argc, char **argv);
void event_init(Event *e);
void event_destroy(Event *e);
void notify(Event *e);
void wait_event(Event *e);
double sim_time(void);
void log_event(const char *fmt, ...);
void delay(double seconds);
void stop_sim(const char *reason);
void sim_init(void);
void sim_free(void);
int total(void);
void *operator_main(void *arg);
void *mechanism_main(void *arg);
void *generator_main(void *arg);
#endif
