#include "sim.h"
#include <assert.h>

static void perform(const char *name, double duration, State next) {
    log_event("%s_START", name);
    delay(duration);
    if (bridge.stop) return;
    bridge.state = next;
    log_event("%s_DONE", name);
}

static void execute(void) {
    switch (bridge.state) {
        case CLOSING:
            perform("BARRIER_CLOSE", cfg.close, CLEARING);
            break;
        case RAISING:
            assert(!bridge.active);
            perform("RAISE", cfg.raise_time, SHIPS_PASSING);
            break;
        case LOWERING:
            perform("LOWER", cfg.lower, OPENING);
            if (bridge.stop) return;
            log_event("LOCKED пролёт зафиксирован");
            perform("BARRIER_OPEN", cfg.open, ROAD_OPEN);
            if (bridge.stop) return;
            bridge.car_turn = true;
            log_event("ROAD_OPEN проезд разрешён");
            break;
        default:
            assert(false);
    }
    notify(&bridge.changed);
}

void *mechanism_main(void *arg) {
    (void)arg;
    pthread_mutex_lock(&mutex);
    while (!bridge.stop) {
        wait_event(&bridge.command);
        if (!bridge.stop) execute();
    }
    pthread_mutex_unlock(&mutex);
    return NULL;
}
