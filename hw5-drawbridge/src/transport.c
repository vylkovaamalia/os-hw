#include "net.h"
#include <math.h>

static double uniform(void) {
    return (rand() + 1.0) / (RAND_MAX + 2.0);
}

int main(int argc, char **argv) {
    if (argc != 7 || (strcmp(argv[3], "car") && strcmp(argv[3], "up") &&
                      strcmp(argv[3], "down"))) {
        fprintf(stderr, "transport IP PORT car|up|down LAMBDA PROB SEED\n");
        return 2;
    }
    double lambda = number(argv[4], .001, 100, 0);
    double probability = number(argv[5], 0, 1, 0);
    srand(number(argv[6], 0, 2147483647, 1));
    int fd = open_socket(argv[1], argv[2], 0);
    double arrival = 0;
    while (client_running(fd, argv[3])) {
        if (now() < arrival) continue;
        int priority = uniform() < probability;
        send_msg(fd, NULL, "%s %d", argv[3], priority);
        arrival = now() - log(uniform()) / lambda;
    }
    close(fd);
    return 0;
}
