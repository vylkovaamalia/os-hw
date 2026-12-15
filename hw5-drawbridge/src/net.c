#include "net.h"
#include <poll.h>
#include <arpa/inet.h>
#include <math.h>
#include <stdarg.h>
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
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr *a = (struct sockaddr *)&addr;
    if (fd < 0 || (server ? bind(fd, a, sizeof(addr)) : connect(fd, a, sizeof(addr))) < 0) {
        perror("UDP");
        exit(1);
    }
    return fd;
}

void send_msg(int fd, const Address *to, const char *fmt, ...) {
    char buf[SIZE];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    sendto(fd, buf, strlen(buf), 0, (const struct sockaddr *)to, to ? sizeof(*to) : 0);
}

int receive(int fd, Address *from, char *buf) {
    socklen_t len = sizeof(Address);
    ssize_t n = recvfrom(fd, buf, SIZE - 1, MSG_DONTWAIT,
                         (struct sockaddr *)from, from ? &len : NULL);
    if (n <= 0) return 0;
    buf[n] = 0;
    return 1;
}


int client_running(int fd, const char *role) {
    static double next, last;
    double t = now();
    if (!last) last = t;
    if (stopped || t - last > 4) {
        if (!stopped) puts("Нет ответа сервера");
        send_msg(fd, NULL, "BYE");
        return 0;
    }
    if (t >= next) {
        send_msg(fd, NULL, "%s", role);
        next = t + 1;
    }
    struct pollfd p = {fd, POLLIN, 0};
    char buf[SIZE];
    if (poll(&p, 1, 10) > 0 && receive(fd, NULL, buf)) {
        last = now();
        if (strcmp(buf, "OK")) puts(buf);
        if (!strncmp(buf, "STOP ", 5)) return 0;
    }
    return 1;
}
