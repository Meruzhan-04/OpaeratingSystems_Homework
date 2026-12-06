#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdbool.h>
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

#define BUFFER_SIZE 8

enum {
    P = 3,
    C = 2,
    K = 5,
    TOTAL_ITEMS = P * K
};

int buffer[BUFFER_SIZE];
int in_pos = 0;
int out_pos = 0;

static sem_t empty_slots;
static sem_t full_slots;
static pthread_mutex_t buffer_mutex;

struct Consumption {
    int consumer_id;
    int item;
};

static struct Consumption consumed[TOTAL_ITEMS];
static int consumed_count;

static void *produce(void *argument)
{
    int id = *(const int *)argument;

    for (int i = 0; i < K; i++) {
        int item = id * K + i + 1;

        wait_semaphore(&empty_slots);
        check_pthread(pthread_mutex_lock(&buffer_mutex), "pthread_mutex_lock");
        buffer[in_pos] = item;
        in_pos = (in_pos + 1) % BUFFER_SIZE;
        check_pthread(pthread_mutex_unlock(&buffer_mutex), "pthread_mutex_unlock");
        check_system(sem_post(&full_slots), "sem_post");
    }

    return NULL;
}

static void *consume(void *argument)
{
    int id = *(const int *)argument;
    int quota = TOTAL_ITEMS / C;

    /* Any leftover items goes to the first consumers. */
    if (id < TOTAL_ITEMS % C) {
        quota++;
    }

    for (int i = 0; i < quota; i++) {
        wait_semaphore(&full_slots);
        check_pthread(pthread_mutex_lock(&buffer_mutex), "pthread_mutex_lock");
        int  item = buffer[out_pos];
        out_pos = (out_pos + 1) % BUFFER_SIZE;
        consumed[consumed_count++] = (struct Consumption){id + 1, item};
        check_pthread(pthread_mutex_unlock(&buffer_mutex), "pthread_mutex_unlock");
        check_system(sem_post(&empty_slots), "sem_post");
    }

    return NULL;
}

int main(void)
{
    pthread_t producers[P];
    pthread_t consumers[C];
    int producer_ids[P];
    int consumer_ids[C];
    bool seen[TOTAL_ITEMS + 1] = {false};

    check_system(sem_init(&empty_slots, 0, BUFFER_SIZE), "sem_init");
    check_system(sem_init(&full_slots, 0, 0), "sem_init");
    check_pthread(pthread_mutex_init(&buffer_mutex, NULL), "pthread_mutex_init");

    for (int i = 0; i < P; i++) {
        producer_ids[i] = i;
        check_pthread(pthread_create(&producers[i], NULL, produce, &producer_ids[i]),
                      "pthread_create");
    }
    for (int i = 0; i < C; i++) {
        consumer_ids[i] = i;
        check_pthread(pthread_create(&consumers[i], NULL, consume, &consumer_ids[i]),
                      "pthread_create");
    }
    for (int i = 0; i < P; i++) {
        check_pthread(pthread_join(producers[i], NULL), "pthread_join");
    }
    for (int i = 0; i < C; i++) {
        check_pthread(pthread_join(consumers[i], NULL), "pthread_join");
    }

    bool all_items_once = consumed_count == TOTAL_ITEMS;
    printf("Buffer size: %d | Producers: %d | Consumers: %d\n", BUFFER_SIZE, P, C);

    for (int i = 0; i < consumed_count; i++) {
        int item = consumed[i].item;
        printf("Consumer %d read item %2d\n", consumed[i].consumer_id, item);

        if (item < 1 || item > TOTAL_ITEMS || seen[item]) {
            all_items_once = false;
        } else {
            seen[item] = true;
        }
    }

    printf("Produced: %d | Consumed: %d\n", TOTAL_ITEMS, consumed_count);
    printf("All items consumed exactly once: %s\n", all_items_once ? "yes" : "no");

    check_pthread(pthread_mutex_destroy(&buffer_mutex), "pthread_mutex_destroy");
    check_system(sem_destroy(&empty_slots), "sem_destroy");
    check_system(sem_destroy(&full_slots), "sem_destroy");

    return all_items_once ? EXIT_SUCCESS : EXIT_FAILURE;
}

