#define _DEFAULT_SOURCE

#include <pthread.h>
#include <stdbool.h>
#include <unistd.h>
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

enum { DEPOSIT_THREADS = 2, WITHDRAW_THREADS = 2, OPERATIONS = 5000 };

long long balance = 0;
static pthread_mutex_t balance_mutex;
static pthread_spinlock_t balance_spinlock;
static bool use_spinlock;
static bool long_section;

static void lock_balance(void)
{
    if (use_spinlock) {
        check_pthread(pthread_spin_lock(&balance_spinlock), "pthread_spin_lock");
    } else {
        check_pthread(pthread_mutex_lock(&balance_mutex), "pthread_mutex_lock");
    }
}

static void enter_critical_section(void)
{
    if (long_section) {
        /* The thread sleep while it holds the lock. */
        lock_balance();
        check_system(usleep(100), "usleep");
    } else {
        lock_balance();
    }
}

static void unlock_balance(void)
{
    if (use_spinlock) {
        check_pthread(pthread_spin_unlock(&balance_spinlock), "pthread_spin_unlock");
    } else {
        check_pthread(pthread_mutex_unlock(&balance_mutex), "pthread_mutex_unlock");
    }
}

static void *deposit(void *argument)
{
    (void)argument;

    for (int i = 0; i < OPERATIONS; i++) {
        enter_critical_section();
        balance++;
        unlock_balance();
    }

    return NULL;
}

static void *withdraw(void *argument)
{
    (void)argument;

    for (int i = 0; i < OPERATIONS; i++) {
        enter_critical_section();
        balance--;

        unlock_balance();
    }

    return NULL;
}

int main(int argc, char *argv[])
{
    pthread_t deposit_threads[DEPOSIT_THREADS];
    pthread_t withdraw_threads[WITHDRAW_THREADS];

    if (argc != 3 ||
        (strcmp(argv[1], "mutex") != 0 && strcmp(argv[1], "spin") != 0) ||
        (strcmp(argv[2], "short") != 0 && strcmp(argv[2], "long") != 0)) {
        fprintf(stderr, "Usage: %s {mutex|spin} {short|long}\n", argv[0]);
        return EXIT_FAILURE;
    }

    use_spinlock = strcmp(argv[1], "spin") == 0;
    long_section = strcmp(argv[2], "long") == 0;

    if (use_spinlock) {
        check_pthread(pthread_spin_init(&balance_spinlock, PTHREAD_PROCESS_PRIVATE),
                      "pthread_spin_init");
    } else {
        check_pthread(pthread_mutex_init(&balance_mutex, NULL), "pthread_mutex_init");
    }

    for (int i = 0; i < DEPOSIT_THREADS; i++) {
        check_pthread(pthread_create(&deposit_threads[i], NULL, deposit, NULL),
                      "pthread_create");
    }
    for (int i = 0; i < WITHDRAW_THREADS; i++) {
        check_pthread(pthread_create(&withdraw_threads[i], NULL, withdraw, NULL),
                      "pthread_create");
    }
    for (int i = 0; i < DEPOSIT_THREADS; i++) {
        check_pthread(pthread_join(deposit_threads[i], NULL), "pthread_join");
    }
    for (int i = 0; i < WITHDRAW_THREADS; i++) {
        check_pthread(pthread_join(withdraw_threads[i], NULL), "pthread_join");
    }

    printf("Mode: %s | Critical section: %s\n", argv[1], argv[2]);
    printf("Final balance: %lld\n", balance);

    if (use_spinlock) {
        check_pthread(pthread_spin_destroy(&balance_spinlock), "pthread_spin_destroy");
    } else {
        check_pthread(pthread_mutex_destroy(&balance_mutex), "pthread_mutex_destroy");
    }

    return balance == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

