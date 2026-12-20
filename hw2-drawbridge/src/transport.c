#include "sim.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void *transport_main(void *arg) {
    Transport *x = arg;
    bool car = x->kind == CAR;
    pthread_mutex_lock(&mutex);
    wait_event(&x->permit);
    if (!bridge.stop) {
        log_event("%s_ENTER %s id=%d wait=%.3f", car ? "CAR" : "SHIP",
                  names[x->kind], x->id, sim_time() - x->arrival);
        bridge.moving = true;
        notify(&bridge.changed);
        delay(car ? cfg.car_cross : cfg.ship_pass);
    }
    if (!bridge.stop) {
        log_event("%s_EXIT %s id=%d", car ? "CAR" : "SHIP", names[x->kind], x->id);
        bridge.active = NULL;
        bridge.moving = false;
        ++bridge.served[x->kind];
        if (cfg.max_served && total() >= cfg.max_served) stop_sim("max-served");
        else notify(&bridge.changed);
    }
    x->used = false;
    pthread_mutex_unlock(&mutex);
    return NULL;
}

/* Завершившийся поток больше не захватывает mutex после сброса used. */
static Transport *free_slot(void) {
    for (int i = 0; i < MAX_THREADS; ++i) {
        Transport *x = &slots[i];
        if (x->used) continue;
        if (x->created) pthread_join(x->thread, NULL);
        x->created = false;
        return x;
    }
    return NULL;
}

static void arrive(Kind kind, bool priority) {
    int id = ++bridge.next_id;
    log_event("ARRIVE %s id=%d priority=%d", names[kind], id, priority);
    if (bridge.count[kind] >= (kind == CAR ? cfg.car_cap : cfg.ship_cap)) {
        ++bridge.rejected[kind];
        log_event("REJECT %s id=%d очередь заполнена", names[kind], id);
        return;
    }
    Transport *x = free_slot();
    if (x) {
        x->kind = kind;
        x->id = id;
        x->priority = priority;
        x->arrival = sim_time();
        int rc = pthread_create(&x->thread, NULL, transport_main, x);
        if (!rc) {
            x->created = x->used = true;
            bridge.queue[bridge.size++] = x;
            ++bridge.count[kind];
            log_event("QUEUE %s id=%d size=%d", names[kind], id, bridge.count[kind]);
            notify(&bridge.changed);
            return;
        }
        log_event("pthread_create: %s", strerror(rc));
    }
    bridge.failed = true;
    stop_sim("transport-error");
}

static double uniform(unsigned *seed) {
    return (rand_r(seed) + 1.0) / (RAND_MAX + 2.0);
}

void *generator_main(void *arg) {
    Kind kind = *(Kind *)arg;
    unsigned seed = (unsigned)cfg.seed + 7919u * kind;
    double prob = kind == CAR ? cfg.prob_car : cfg.prob_ship;
    pthread_mutex_lock(&mutex);
    while (!bridge.stop) {
        double interval = -log(uniform(&seed)) / cfg.lambda[kind];
        delay(interval);
        if (!bridge.stop) arrive(kind, uniform(&seed) < prob);
    }
    pthread_mutex_unlock(&mutex);
    return NULL;
}
