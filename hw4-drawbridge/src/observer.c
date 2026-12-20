#include "net.h"

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "observer IP PORT\n");
        return 2;
    }
    int fd = open_socket(argv[1], argv[2], 0);
    if (send_byte(fd, 'O')) {
        while (client_running(fd, -1)) {}
    }
    close(fd);
    return 0;
}
