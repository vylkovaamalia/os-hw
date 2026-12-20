#include "bridge.h"
#include <errno.h>
#include <poll.h>
#include <stdarg.h>

#define LIMIT 64
#define BUFFER 65536

typedef struct {
    int fd, role;
    double connected;
    char out[BUFFER];
    size_t pending;
} Client;

static Client clients[LIMIT];
static double begin;

static void disconnect_client(Client *c);

/* Медленный клиент не должен блокировать остальных. */
static void queue_text(Client *c, const char *line) {
    size_t n = strlen(line);
    if (c->pending + n > BUFFER) {
        disconnect_client(c);
        return;
    }
    memcpy(c->out + c->pending, line, n);
    c->pending += n;
}

static void flush_client(Client *c) {
    if (!c->pending) return;
    ssize_t n = send(c->fd, c->out, c->pending, MSG_DONTWAIT | MSG_NOSIGNAL);
    if (n < 0) {
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
            disconnect_client(c);
        return;
    }
    c->pending -= n;
    memmove(c->out, c->out + n, c->pending);
}

void event(int role, const char *fmt, ...) {
    char text[640], line[SIZE];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    snprintf(line, sizeof(line), "[%7.3f] %s\n", now() - begin, text);
    if (role < 0 || cfg.verbose) fputs(line, stdout);
    for (int i = 0; i < LIMIT; ++i) {
        Client *c = &clients[i];
        if (c->fd >= 0 && (c->role == OBSERVER || (role >= 0 && c->role == role)))
            queue_text(c, line);
    }
}

static void disconnect_client(Client *c) {
    int fd = c->fd;
    c->fd = -1;
    close(fd);
    if (c->role >= 0) event(-1, "OFFLINE %s fd=%d", roles[c->role], fd);
}

static void accept_client(int listener) {
    int fd = accept(listener, NULL, NULL);
    if (fd < 0) return;
    for (int i = 0; i < LIMIT; ++i) {
        Client *c = &clients[i];
        if (c->fd >= 0) continue;
        c->fd = fd;
        c->role = -1;
        c->pending = 0;
        c->connected = now();
        return;
    }
    send(fd, "STOP server full\n", 17, MSG_DONTWAIT);
    close(fd);
}

static void register_client(Client *c, char code) {
    switch (code) {
        case 'C': c->role = CAR; break;
        case 'U': c->role = UP; break;
        case 'D': c->role = DOWN; break;
        case 'O': c->role = OBSERVER; break;
        default: disconnect_client(c); return;
    }
    event(-1, "ONLINE %s fd=%d", roles[c->role], c->fd);
    if (c->role == OBSERVER) {
        Bridge *b = &bridge;
        char line[SIZE];
        snprintf(line, sizeof(line),
                 "STATE %s car=%d up=%d down=%d group=%d active=%s#%u served=%d\n",
                 states[b->state], b->count[0], b->count[1], b->count[2],
                 b->end - b->first, b->active.id ? roles[b->active.role] : "-",
                 b->active.id, total());
        queue_text(c, line);
    }
}

static void read_client(Client *c) {
    char buf[64];
    ssize_t n = recv(c->fd, buf, sizeof(buf), MSG_DONTWAIT);
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return;
    if (n <= 0) {
        disconnect_client(c);
        return;
    }
    /* В одном чтении могут прийти сразу роль и несколько заявок. */
    for (ssize_t i = 0; i < n && c->fd >= 0; ++i) {
        if (c->role < 0) register_client(c, buf[i]);
        else if (c->role != OBSERVER && (buf[i] == '0' || buf[i] == '1'))
            enqueue(c->role, buf[i] - '0');
        else disconnect_client(c);
    }
}

static void process_clients(int listener) {
    struct pollfd p[LIMIT + 1];
    p[LIMIT] = (struct pollfd){listener, POLLIN, 0};
    for (int i = 0; i < LIMIT; ++i) {
        Client *c = &clients[i];
        if (c->fd >= 0 && c->role < 0 && now() - c->connected > 5)
            disconnect_client(c);
        p[i] = (struct pollfd){c->fd, POLLIN, 0};
        if (c->pending) p[i].events |= POLLOUT;
    }
    if (poll(p, LIMIT + 1, 10) <= 0) return;
    for (int i = 0; i < LIMIT; ++i) {
        Client *c = &clients[i];
        if (c->fd < 0) continue;
        if (p[i].revents & (POLLIN | POLLHUP | POLLERR)) read_client(c);
        if (c->fd >= 0 && (p[i].revents & POLLOUT)) flush_client(c);
    }
    if (p[LIMIT].revents & POLLIN) accept_client(listener);
}

static void finish(const char *reason) {
    summary();
    char line[64];
    snprintf(line, sizeof(line), "STOP %s\n", reason);
    fputs(line, stdout);
    for (int i = 0; i < LIMIT; ++i)
        if (clients[i].fd >= 0) queue_text(&clients[i], line);

    /* Ограничиваем ожидание, если кто-то перестал читать ответы. */
    double end = now() + .5;
    while (now() < end) {
        int pending = 0;
        for (int i = 0; i < LIMIT; ++i) {
            Client *c = &clients[i];
            if (c->fd < 0) continue;
            flush_client(c);
            if (c->fd >= 0 && c->pending) ++pending;
        }
        if (!pending) break;
        usleep(1000);
    }
    for (int i = 0; i < LIMIT; ++i)
        if (clients[i].fd >= 0) close(clients[i].fd);
}

int main(int argc, char **argv) {
    configure(argc, argv);
    int listener = open_socket(argv[1], argv[2], 1);
    for (int i = 0; i < LIMIT; ++i) clients[i].fd = -1;
    begin = now();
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
        process_clients(listener);
    }
    close(listener);
    finish(reason);
    return 0;
}
