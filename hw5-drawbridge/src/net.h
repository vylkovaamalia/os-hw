#ifndef NET_H
#define NET_H

#include <signal.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SIZE 1024
typedef struct sockaddr_in Address;
extern volatile sig_atomic_t stopped;

double now(void);
double number(const char *s, double min, double max, int integer);
int open_socket(const char *ip, const char *port, int server);
void send_msg(int fd, const Address *to, const char *fmt, ...);
int receive(int fd, Address *from, char *buf);
int client_running(int fd, const char *role);
#endif
