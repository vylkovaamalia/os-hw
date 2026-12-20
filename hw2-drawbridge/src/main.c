#include "sim.h"
#include <signal.h>
#include <string.h>

static void launch(pthread_t *workers, int *count, void *(*run)(void *), void *arg) {
    if (bridge.stop) return;
    int rc = pthread_create(&workers[*count], NULL, run, arg);
    if (rc) {
        log_event("pthread_create: %s", strerror(rc));
        bridge.failed = true;
        stop_sim("thread-error");
    } else {
        ++*count;
    }
}

int main(int argc, char **argv) {
    config_parse(argc, argv);
    /* Все потоки наследуют маску. Сигналы принимает только главный поток. */
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &signals, NULL);
    sim_init();

    pthread_t workers[5];
    Kind kinds[] = {CAR, UP, DOWN};
    int count = 0;
    pthread_mutex_lock(&mutex);
    launch(workers, &count, operator_main, NULL);
    launch(workers, &count, mechanism_main, NULL);
    for (int i = 0; i < 3; ++i) {
        if (cfg.lambda[i] > 0) launch(workers, &count, generator_main, &kinds[i]);
    }

    while (!bridge.stop) {
        double left = cfg.shift_end - sim_time();
        if (cfg.shift_end > 0 && left <= 0) {
            stop_sim("shift-end");
            break;
        }
        long ns = cfg.shift_end && left < .01 ? (long)(left * 1e9) : 10000000;
        struct timespec timeout = {0, ns};
        pthread_mutex_unlock(&mutex);
        int sig = sigtimedwait(&signals, NULL, &timeout);
        pthread_mutex_lock(&mutex);
        if (sig == SIGINT || sig == SIGTERM) stop_sim(sig == SIGINT ? "SIGINT" : "SIGTERM");
        if (bridge.failed) stop_sim("error");
    }
    pthread_mutex_unlock(&mutex);

    for (int i = 0; i < count; ++i) pthread_join(workers[i], NULL);
    for (int i = 0; i < MAX_THREADS; ++i)
        if (slots[i].created) pthread_join(slots[i].thread, NULL);
    sim_free();
    return bridge.failed ? 1 : 0;
}
