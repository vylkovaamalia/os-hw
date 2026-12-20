#include "sim.h"
#include <assert.h>
#include <string.h>

/* При равном приоритете выбирается первый в очереди.
   Достигшие порога ожидания идут перед приоритетными. */
static int pick(bool car) {
    double t = sim_time();
    double limit = car ? cfg.car_wait : cfg.ship_wait;
    int best = -1, rank = -1;
    for (int i = 0; i < bridge.size; ++i) {
        Transport *x = bridge.queue[i];
        if ((x->kind == CAR) != car) continue;
        int r = cfg.priority && x->priority;
        if (t - x->arrival >= limit) r = 2;
        if (r > rank) {
            best = i;
            rank = r;
        }
    }
    return best;
}

static Transport *take(int i) {
    Transport **q = bridge.queue;
    Transport *x = q[i];
    --bridge.count[x->kind];
    --bridge.size;
    memmove(q + i, q + i + 1, (bridge.size - i) * sizeof(*q));
    return x;
}

static void allow(Transport *x) {
    assert(!bridge.active);
    assert(x->kind == CAR ? bridge.state == ROAD_OPEN : bridge.state == SHIPS_PASSING);
    bridge.active = x;
    notify(&x->permit);
}

static void command(State state) {
    assert(state == CLOSING || !bridge.active);
    bridge.state = state;
    notify(&bridge.command);
}

static bool need_close(int car, int ship) {
    if (ship < 0) return false;
    if (car < 0) return true;
    if (bridge.car_turn) return false;
    Transport *c = bridge.queue[car], *s = bridge.queue[ship];
    double t = sim_time();
    if (t - s->arrival >= cfg.ship_wait) return true;
    if (t - c->arrival >= cfg.car_wait) return false;
    return cfg.priority && s->priority && !c->priority;
}

static void review_road(void) {
    /* Дожидаемся фактического въезда машины, получившей разрешение. */
    if (bridge.active && !bridge.moving) return;
    int car = pick(true), ship = pick(false);
    if (need_close(car, ship)) {
        log_event("ROAD_STOP въезд запрещён");
        command(CLOSING);
    } else if (car >= 0 && !bridge.active) {
        bridge.car_turn = false;
        allow(take(car));
    }
}

static void form_group(void) {
    bridge.first = bridge.end = 0;
    while (bridge.end < cfg.max_group) {
        int i = pick(false);
        if (i < 0) break;
        Transport *x = take(i);
        bridge.group[bridge.end++] = x;
        log_event("GROUP %s id=%d place=%d", names[x->kind], x->id, bridge.end);
    }
    log_event("WATER_OPEN проход разрешён, судов в группе %d", bridge.end);
}

static void review(void) {
    Bridge *b = &bridge;
    if (b->state == ROAD_OPEN) review_road();
    else if (b->state == CLEARING && !b->active) {
        log_event("ROAD_CLEAR дорожное полотно свободно");
        command(RAISING);
    } else if (b->state == SHIPS_PASSING && !b->active) {
        if (!b->end) form_group();
        if (b->first < b->end) allow(b->group[b->first++]);
        else {
            b->first = b->end = 0;
            log_event("WATER_STOP проход запрещён");
            command(LOWERING);
        }
    }
}

void *operator_main(void *arg) {
    (void)arg;
    pthread_mutex_lock(&mutex);
    while (!bridge.stop) {
        wait_event(&bridge.changed);
        if (!bridge.stop) review();
    }
    pthread_mutex_unlock(&mutex);
    return NULL;
}
