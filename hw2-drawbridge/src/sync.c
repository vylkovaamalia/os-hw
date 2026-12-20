#include "sim.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

void event_init(Event *e) {
#ifdef USE_COND
    int rc = pthread_cond_init(&e->cond, NULL);
    if (rc) errno = rc;
#else
    int rc = sem_init(&e->sem, 0, 0);
#endif
    if (rc) {
        perror("event_init");
        exit(1);
    }
}

void event_destroy(Event *e) {
#ifdef USE_COND
    pthread_cond_destroy(&e->cond);
#else
    sem_destroy(&e->sem);
#endif
}

/* Вызываются с захваченным mutex. У каждого события один получатель.
   Несколько изменений до пробуждения требуют одной проверки состояния. */
void notify(Event *e) {
    if (e->ready) return;
    e->ready = true;
#ifdef USE_COND
    pthread_cond_signal(&e->cond);
#else
    sem_post(&e->sem);
#endif
}

void wait_event(Event *e) {
#ifdef USE_COND
    while (!e->ready) pthread_cond_wait(&e->cond, &mutex);
#else
    pthread_mutex_unlock(&mutex);
    while (sem_wait(&e->sem) == -1 && errno == EINTR) {}
    pthread_mutex_lock(&mutex);
#endif
    e->ready = false;
}
