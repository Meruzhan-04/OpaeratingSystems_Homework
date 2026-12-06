#define _POSIX_C_SOURCE 200809L

#include <pthread.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline void check_pthread(int result, const char *operation)
{
    if (result != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(result));
        exit(EXIT_FAILURE);
    }
}

enum { N = 4, M = 1000000 };
enum Mode { UNSYNC, MUTEX, SPIN };

long long counter = 0;
static pthread_mutex_t counter_mutex;
static pthread_spinlock_t counter_spinlock;

static void *increment_counter(void *argument)
{
    enum Mode mode = *(const enum Mode *)argument;

    /* Each thread use the same counter. */
    switch (mode) {
    case UNSYNC:
        for (int i = 0; i < M; i++) {
            counter++;
        }
        break;

    case MUTEX:
        for (int i = 0; i < M; i++) {
            check_pthread(pthread_mutex_lock(&counter_mutex), "pthread_mutex_lock");
            counter++;
            check_pthread(pthread_mutex_unlock(&counter_mutex), "pthread_mutex_unlock");
        }
        break;
    case SPIN:
        for (int i = 0; i < M; i++) {
            check_pthread(pthread_spin_lock(&counter_spinlock), "pthread_spin_lock");
            counter++;
            check_pthread(pthread_spin_unlock(&counter_spinlock), "pthread_spin_unlock");
        }
        break;
    }

    return NULL;
}

int main(int argc, char *argv[])
{
    pthread_t threads[N];
    enum Mode mode;
    long long expected = (long long)N * M;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s {none|mutex|spin}\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "none") == 0) {
        mode = UNSYNC;
    } else if (strcmp(argv[1], "mutex") == 0) {
        mode = MUTEX;
        check_pthread(pthread_mutex_init(&counter_mutex, NULL), "pthread_mutex_init");
    } else if (strcmp(argv[1], "spin") == 0) {
        mode = SPIN;
        check_pthread(pthread_spin_init(&counter_spinlock, PTHREAD_PROCESS_PRIVATE),
                      "pthread_spin_init");
    } else {
        fprintf(stderr, "Usage: %s {none|mutex|spin}\n", argv[0]);
        return EXIT_FAILURE;
    }

    for (int i = 0; i < N; i++) {
        check_pthread(pthread_create(&threads[i], NULL, increment_counter, &mode),
                      "pthread_create");
    }
    for (int i = 0; i < N; i++) {
        check_pthread(pthread_join(threads[i], NULL), "pthread_join");
    }

    printf("Mode: %s (%d threads x %d increments)\n", argv[1], N, M);
    printf("Expected counter: %lld\n", expected);
    printf("Actual counter:   %lld\n", counter);

    if (mode == MUTEX) {
        check_pthread(pthread_mutex_destroy(&counter_mutex), "pthread_mutex_destroy");
    } else if (mode == SPIN) {
        check_pthread(pthread_spin_destroy(&counter_spinlock), "pthread_spin_destroy");
    }

    return mode == UNSYNC || counter == expected ? EXIT_SUCCESS : EXIT_FAILURE;
}
