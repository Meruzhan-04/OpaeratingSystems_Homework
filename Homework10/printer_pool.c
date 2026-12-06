#define _DEFAULT_SOURCE

#include <pthread.h>
#include <unistd.h>

#include <errno.h>
#include <semaphore.h>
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

static inline void check_system(int result, const char *operation)
{
    if (result == -1) {
        perror(operation);
        exit(EXIT_FAILURE);
    }
}

static inline void wait_semaphore(sem_t *semaphore)
{
    int result;

    do {
        result = sem_wait(semaphore);
    } while (result == -1 && errno == EINTR);

    check_system(result, "sem_wait");
}

enum { K = 3, N = 8 };

static sem_t printers;
static pthread_mutex_t log_mutex;
static int active_printers;
static int  peak_printers;

static void *print_job(void *argument)
{
    int id = *(const int *)argument;

    wait_semaphore(&printers);

    check_pthread(pthread_mutex_lock(&log_mutex), "pthread_mutex_lock");
    active_printers++;
    if (active_printers > peak_printers) {
        peak_printers = active_printers;
    }
    printf("Thread %d is printing. Active: %d/%d\n", id, active_printers, K);
    check_pthread(pthread_mutex_unlock(&log_mutex), "pthread_mutex_unlock");

    check_system(usleep(100000), "usleep");

    check_pthread(pthread_mutex_lock(&log_mutex), "pthread_mutex_lock");
    active_printers--;

    printf("Thread %d finished.    Active: %d/%d\n", id, active_printers, K);
    check_pthread(pthread_mutex_unlock(&log_mutex), "pthread_mutex_unlock");

    check_system(sem_post(&printers), "sem_post");

    return NULL;
}

int main(void)
{
    pthread_t jobs[N];
    int ids[N];

    check_system(sem_init(&printers, 0, K), "sem_init");
    check_pthread(pthread_mutex_init(&log_mutex, NULL), "pthread_mutex_init");

    printf("Printers: %d | Print jobs: %d\n", K, N);
    for (int i = 0; i < N; i++) {
        ids[i] = i + 1;
        check_pthread(pthread_create(&jobs[i], NULL, print_job, &ids[i]),
                      "pthread_create");
    }
    for (int i = 0; i < N; i++) {
        check_pthread(pthread_join(jobs[i], NULL), "pthread_join");
    }

    printf("Maximum simultaneous jobs: %d (limit: %d)\n", peak_printers, K);
    check_pthread(pthread_mutex_destroy(&log_mutex), "pthread_mutex_destroy");
    check_system(sem_destroy(&printers), "sem_destroy");

    return peak_printers <= K && active_printers == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
