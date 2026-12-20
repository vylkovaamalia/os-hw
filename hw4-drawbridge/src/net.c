#include "net.h"
#include <poll.h>
#include <arpa/inet.h>
#include <math.h>
#include <errno.h>
#include <time.h>

volatile sig_atomic_t stopped;

static void stop(int sig) {
    (void)sig;
    stopped = 1;
}

double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

double number(const char *s, double min, double max, int integer) {
    char *end;
    double x = strtod(s, &end);
    if (!*s || *end || !isfinite(x) || x < min || x > max ||
        (integer && (int)x != x)) {
        fprintf(stderr, "Некорректное значение: %s\n", s);
        exit(2);
    }
    return x;
}

int open_socket(const char *ip, const char *port, int server) {
    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    setvbuf(stdout, NULL, _IOLBF, 0);
    Address addr = {.sin_family = AF_INET, .sin_port = htons(number(port, 1, 65535, 1))};
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
        fprintf(stderr, "Некорректный IPv4\n");
        exit(2);
    }
    signal(SIGPIPE, SIG_IGN);
    int fd = socket(AF_INET, server ? SOCK_STREAM | SOCK_NONBLOCK : SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        exit(1);
    }
    struct sockaddr *a = (struct sockaddr *)&addr;
    if (server) {
        int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (bind(fd, a, sizeof(addr)) < 0 || listen(fd, 64) < 0) {
            perror("bind/listen");
            exit(1);
        }
    } else if (connect(fd, a, sizeof(addr)) < 0) {
        perror("connect");
        exit(1);
    }
    return fd;
}

/* Команда клиента всегда занимает один байт. */
int send_byte(int fd, char value) {
    return send(fd, &value, 1, MSG_NOSIGNAL) == 1;
}

/* Ответы сервера выводим как поток текста без привязки к границам recv. */
int client_running(int fd, int timeout) {
    if (stopped) return 0;
    struct pollfd p = {fd, POLLIN, 0};
    int ready = poll(&p, 1, timeout);
    if (ready < 0) return errno == EINTR && !stopped;
    if (!ready) return 1;
    char buf[SIZE];
    ssize_t n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) return 0;
    fwrite(buf, 1, n, stdout);
    fflush(stdout);
    return 1;
}
