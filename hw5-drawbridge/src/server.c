#include "bridge.h"
#include <poll.h>
#include <stdarg.h>

#define MAX_CLIENTS 64

typedef struct {
    Address addr;
    int role;
    double last;
} Client;

static Client clients[MAX_CLIENTS];
static int fd;
static double begin;

void event(int role, const char *fmt, ...) {
    char text[640];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);

    double t = now() - begin;
    printf("[%7.3f] %s\n", t, text);
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        Client *c = &clients[i];
        if (c->last && (c->role == OBSERVER || c->role == role))
            send_msg(fd, &c->addr, "[%7.3f] %s", t, text);
    }
}

static Client *find_client(Address addr) {
    Client *free_slot = NULL;
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        Client *c = &clients[i];
        if (!c->last) free_slot = c;
        else if (c->addr.sin_port == addr.sin_port &&
                 c->addr.sin_addr.s_addr == addr.sin_addr.s_addr) return c;
    }
    return free_slot;
}

static void disconnect_client(Client *c) {
    c->last = 0;
    event(-1, "OFFLINE %s port=%d", roles[c->role], ntohs(c->addr.sin_port));
}

static void handle(Address addr, const char *buf) {
    Client *c = find_client(addr);
    if (!c) {
        send_msg(fd, &addr, "STOP server full");
        return;
    }
    if (!strcmp(buf, "BYE")) {
        if (c->last) disconnect_client(c);
        return;
    }

    char name[16];
    int priority;
    int fields = sscanf(buf, "%15s %d", name, &priority);
    if (fields < 1) return;
    int role = CAR;
    while (role <= OBSERVER && strcmp(name, roles[role])) ++role;
    if (role > OBSERVER) return;

    if (!c->last) {
        *c = (Client){addr, role, now()};
        event(-1, "ONLINE %s port=%d", name, ntohs(addr.sin_port));
    }
    if (role != c->role) return;
    c->last = now();
    if (role == OBSERVER) {
        send_msg(fd, &addr, "STATE %s car=%d up=%d down=%d group=%d active=%s#%u served=%d",
                 states[bridge.state], bridge.count[0], bridge.count[1], bridge.count[2],
                 bridge.end - bridge.first, bridge.active.id ? roles[bridge.active.role] : "-",
                 bridge.active.id, total());
    } else if (fields == 2 && (priority == 0 || priority == 1)) {
        enqueue(role, priority);
    } else {
        send_msg(fd, &addr, "OK");
    }
}

int main(int argc, char **argv) {
    configure(argc, argv);
    fd = open_socket(argv[1], argv[2], 1);
    begin = now();
    struct pollfd p = {fd, POLLIN, 0};
    event(-1, "ROAD_OPEN шлагбаумы открыты, проезд разрешён");
    const char *reason = "signal";
    while (!stopped) {
        if (cfg.shift_end && now() - begin >= cfg.shift_end) {
            reason = "shift-end";
            break;
        }
        review();
        if (cfg.max_served && total() >= cfg.max_served) {
            reason = "max-served";
            break;
        }
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            Client *c = &clients[i];
            if (c->last && now() - c->last > 3) disconnect_client(c);
        }
        Address addr;
        char buf[SIZE];
        if (poll(&p, 1, 10) > 0 && receive(fd, &addr, buf)) handle(addr, buf);
    }
    summary();
    printf("STOP %s\n", reason);
    for (int i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i].last) send_msg(fd, &clients[i].addr, "STOP %s", reason);
    close(fd);
    return 0;
}
