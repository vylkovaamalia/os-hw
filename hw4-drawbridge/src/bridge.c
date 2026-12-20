#include "bridge.h"
#include <assert.h>

Bridge bridge;
const char *roles[] = {"car", "up", "down", "observer"};
const char *states[] = {"ROAD_OPEN", "CLOSING", "CLEARING", "RAISING",
                        "SHIPS_PASSING", "LOWERING", "OPENING"};

int total(void) {
    return bridge.served[0] + bridge.served[1] + bridge.served[2];
}

void enqueue(int role, int priority) {
    Bridge *b = &bridge;
    Transport x = {++b->next_id, role, priority, now()};
    event(role, "ARRIVE %s #%u priority=%d", roles[role], x.id, priority);
    if (b->count[role] >= (role == CAR ? cfg.car_cap : cfg.ship_cap)) {
        ++b->rejected[role];
        event(role, "REJECT %s #%u очередь заполнена", roles[role], x.id);
        return;
    }
    b->queue[b->size++] = x;
    ++b->count[role];
    event(role, "QUEUE %s #%u в очереди %d", roles[role], x.id, b->count[role]);
}

/* При достижении порога ожидания порядок вновь определяется временем прибытия. */
static int pick(int cars, double t) {
    int best = -1, rank = -1;
    double limit = cars ? cfg.car_wait : cfg.ship_wait;
    for (int i = 0; i < bridge.size; ++i) {
        Transport x = bridge.queue[i];
        if ((x.role == CAR) != cars) continue;
        int r = t - x.arrival >= limit ? 2 : cfg.priority && x.priority;
        if (r > rank) {
            best = i;
            rank = r;
        }
    }
    return best;
}

static Transport take(int i) {
    Bridge *b = &bridge;
    assert(i >= 0 && i < b->size);
    Transport x = b->queue[i];
    --b->count[x.role];
    --b->size;
    memmove(b->queue + i, b->queue + i + 1, (b->size - i) * sizeof(x));
    return x;
}

static void start(Transport x) {
    Bridge *b = &bridge;
    assert(!b->active.id);
    assert(x.role == CAR ? b->state == ROAD_OPEN : b->state == SHIPS_PASSING);
    b->active = x;
    b->finish = now() + (x.role == CAR ? cfg.car_time : cfg.ship_time);
    event(x.role, "%s %s #%u ожидание %.3f с", x.role == CAR ? "CAR_ENTER" : "SHIP_ENTER",
          roles[x.role], x.id, now() - x.arrival);
}

static void operate(State state, double duration) {
    assert(state == CLOSING || !bridge.active.id);
    bridge.state = state;
    bridge.operation_end = now() + duration;
    event(-1, "%s время операции %.3f с", states[state], duration);
}

static void form_group(void) {
    Bridge *b = &bridge;
    b->first = b->end = 0;
    double t = now();
    while (b->end < cfg.group_size) {
        int i = pick(0, t);
        if (i < 0) break;
        Transport x = take(i);
        b->group[b->end++] = x;
        event(x.role, "GROUP %s #%u место %d", roles[x.role], x.id, b->end);
    }
    b->state = SHIPS_PASSING;
    event(-1, "SHIPS_PASSING пролёт поднят, проход разрешён, группа %d", b->end);
}

/* Механизм работает по таймеру, пока оператор принимает новые заявки. */
static void finish_operation(void) {
    bridge.operation_end = 0;
    switch (bridge.state) {
        case CLOSING:
            bridge.state = CLEARING;
            event(-1, "CLEARING шлагбаумы закрыты, ждём освобождения моста");
            break;
        case RAISING:
            form_group();
            break;
        case LOWERING:
            event(-1, "LOCKED пролёт опущен и зафиксирован");
            operate(OPENING, cfg.open_time);
            break;
        case OPENING:
            bridge.state = ROAD_OPEN;
            bridge.car_turn = 1;
            event(-1, "ROAD_OPEN шлагбаумы открыты, проезд разрешён");
            break;
        default: break;
    }
}

static void road(double t) {
    Bridge *b = &bridge;
    int car = pick(1, t), ship = pick(0, t);
    int close = ship >= 0 && car < 0;
    if (ship >= 0 && car >= 0 && !b->car_turn) {
        Transport c = b->queue[car], s = b->queue[ship];
        int urgent = cfg.priority && s.priority && !c.priority;
        close = t - s.arrival >= cfg.ship_wait ||
                (urgent && t - c.arrival < cfg.car_wait);
    }
    if (close) {
        event(-1, "ROAD_STOP въезд запрещён");
        operate(CLOSING, cfg.close_time);
    } else if (car >= 0 && !b->active.id) {
        b->car_turn = 0;
        start(take(car));
    }
}

void review(void) {
    Bridge *b = &bridge;
    double t = now();
    if (b->active.id && t >= b->finish) {
        Transport x = b->active;
        ++b->served[x.role];
        b->active.id = 0;
        event(x.role, "%s %s #%u", x.role == CAR ? "CAR_EXIT" : "SHIP_EXIT",
              roles[x.role], x.id);
        if (cfg.max_served && total() >= cfg.max_served) return;
    }
    if (b->operation_end && t >= b->operation_end) finish_operation();
    if (b->state == ROAD_OPEN) road(t);
    if (b->state == CLEARING && !b->active.id) {
        event(-1, "ROAD_CLEAR полотно свободно");
        operate(RAISING, cfg.raise_time);
    }
    if (b->state == SHIPS_PASSING && !b->active.id) {
        if (b->first < b->end) start(b->group[b->first++]);
        else {
            event(-1, "WATER_STOP проход запрещён");
            operate(LOWERING, cfg.lower_time);
        }
    }
}

void summary(void) {
    Bridge *b = &bridge;
    event(-1, "TOTAL served=%d car=%d up=%d down=%d rejected=%d/%d/%d",
          total(), b->served[0], b->served[1], b->served[2],
          b->rejected[0], b->rejected[1], b->rejected[2]);
    event(-1, "LEFT car=%d up=%d down=%d group=%d active=%u state=%s",
          b->count[0], b->count[1], b->count[2], b->end - b->first,
          b->active.id, states[b->state]);
    for (int i = 0; i < b->size; ++i) {
        Transport x = b->queue[i];
        event(x.role, "WAIT %s #%u priority=%d", roles[x.role], x.id, x.priority);
    }
    for (int i = b->first; i < b->end; ++i)
        event(-1, "IN_GROUP %s #%u", roles[b->group[i].role], b->group[i].id);
}
