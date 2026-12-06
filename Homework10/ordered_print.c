#define _POSIX_C_SOURCE 200809L

#include <pthread.h>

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

enum { N = 5 };

static sem_t semA;
static sem_t semB;
static sem_t semC;


static void print_turn(char letter, sem_t *own_semaphore, sem_t *next_semaphore)
{
    for (int i = 0; i < N; i++) {
        wait_semaphore(own_semaphore);
        printf("%c %d\n", letter, i);
        check_system(sem_post(next_semaphore), "sem_post");
    }
}

static void *thread_A(void *argument)
{
    (void)argument;
    print_turn('A', &semA, &semB);
    return NULL;
}

static void *thread_B(void *argument)
{
    (void)argument;
    print_turn('B', &semB, &semC);
    return NULL;
}

static void *thread_C(void *argument)
{
    (void)argument;
    print_turn('C', &semC, &semA);
    return NULL;
}

int main(void)
{
    pthread_t a;
    pthread_t  b;
    pthread_t c;

    check_system(sem_init(&semA, 0, 1), "sem_init");
    check_system(sem_init(&semB, 0, 0), "sem_init");
    check_system(sem_init(&semC, 0, 0), "sem_init");

    check_pthread(pthread_create(&a, NULL, thread_A, NULL), "pthread_create");
    check_pthread(pthread_create(&b, NULL, thread_B, NULL), "pthread_create");
    check_pthread(pthread_create(&c, NULL, thread_C, NULL), "pthread_create");

    check_pthread(pthread_join(a, NULL), "pthread_join");
    check_pthread(pthread_join(b, NULL), "pthread_join");
    check_pthread(pthread_join(c, NULL), "pthread_join");

    check_system(sem_destroy(&semA), "sem_destroy");
    check_system(sem_destroy(&semB), "sem_destroy");
    check_system(sem_destroy(&semC), "sem_destroy");

    return EXIT_SUCCESS;
}
