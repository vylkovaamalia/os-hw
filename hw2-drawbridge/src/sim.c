#include "sim.h"
#include <fcntl.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

Bridge bridge;
Transport slots[MAX_THREADS];
const char *names[] = {"car", "up", "down"};
static int log_fd;
static double start;

static double clock_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

double sim_time(void) {
    return clock_now() - start;
}

void log_event(const char *fmt, ...) {
    char text[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    double t = sim_time();
    dprintf(STDOUT_FILENO, "[t=%7.3f] %s\n", t, text);
    if (dprintf(log_fd, "[t=%7.3f] %s\n", t, text) < 0) bridge.failed = true;
}

/* На время движения освобождаем mutex. Проверяем остановку каждые 20 мс. */
void delay(double seconds) {
    double end = sim_time() + seconds;
    while (!bridge.stop) {
        double left = end - sim_time();
        if (left <= 0) break;
        struct timespec dt = {0, (long)(fmin(left, 0.02) * 1e9)};
        pthread_mutex_unlock(&mutex);
        nanosleep(&dt, NULL);
        pthread_mutex_lock(&mutex);
    }
}

int total(void) {
    return bridge.served[CAR] + bridge.served[UP] + bridge.served[DOWN];
}

void stop_sim(const char *reason) {
    if (bridge.stop) return;
    bridge.stop = true;
    log_event("STOP %s", reason);
    notify(&bridge.changed);
    notify(&bridge.command);
    for (int i = 0; i < MAX_THREADS; ++i)
        if (slots[i].used) notify(&slots[i].permit);
}

void sim_init(void) {
    log_fd = open("sim.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (log_fd < 0) {
        perror("sim.log");
        exit(1);
    }
    start = clock_now();
    event_init(&bridge.changed);
    event_init(&bridge.command);
    for (int i = 0; i < MAX_THREADS; ++i) event_init(&slots[i].permit);
    log_event("START seed=%d strategy=%s max_served=%d shift_end=%g", cfg.seed,
              cfg.priority ? "priority" : "fifo", cfg.max_served, cfg.shift_end);
    log_event("ROAD_OPEN шлагбаумы открыты, проезд разрешён");
}

void sim_free(void) {
    Bridge *b = &bridge;
    log_event("=== Итог ===");
    log_event("SERVED total=%d cars=%d up=%d down=%d", total(),
              b->served[CAR], b->served[UP], b->served[DOWN]);
    log_event("REJECTED cars=%d up=%d down=%d", b->rejected[0], b->rejected[1], b->rejected[2]);
    log_event("LEFT cars=%d up=%d down=%d group=%d active=%d", b->count[0],
              b->count[1], b->count[2], b->end - b->first, b->active ? b->active->id : 0);
    for (int i = 0; i < b->size; ++i) {
        Transport *x = b->queue[i];
        log_event("WAIT %s id=%d priority=%d", names[x->kind], x->id, x->priority);
    }
    for (int i = b->first; i < b->end; ++i)
        log_event("IN_GROUP %s id=%d", names[b->group[i]->kind], b->group[i]->id);
    for (int i = 0; i < MAX_THREADS; ++i) event_destroy(&slots[i].permit);
    event_destroy(&b->changed);
    event_destroy(&b->command);
    pthread_mutex_destroy(&mutex);
    if (close(log_fd)) b->failed = true;
}
