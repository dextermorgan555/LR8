/*
 * Філософи, що обідають.
 * Запуск: ./lab8_3            - усі беруть спочатку ліву виделку
 *         ./lab8_3 ordered    - спочатку виделка з меншим номером
 *         ./lab8_3 deadlock   - демонстрація: пауза між лівою і правою
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

#define N            5
#define PORTIONS     3      /* скільки разів треба поїсти */
#define THINK_MIN  100      /* мс */
#define THINK_MAX  300
#define EAT_MIN    100
#define EAT_MAX    300
#define PATIENCE  2000      /* мс: межа очікування обох виделок */

static pthread_mutex_t forks[N];
static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
static char fork_state[N + 1] = "OOOOO";   /* захищено log_lock */
static bool ordered = false;
static bool force_deadlock = false;
static int meals[N];
static bool asleep[N];

/* Друк події. Викликати лише із захопленим log_lock */
static void log_locked(const char *fmt, ...)
{
    struct timespec ts;
    struct tm tm;
    va_list ap;

    clock_gettime(CLOCK_REALTIME, &ts);
    localtime_r(&ts.tv_sec, &tm);
    printf("%02d:%02d:%02d.%03ld ", tm.tm_hour, tm.tm_min, tm.tm_sec,
           ts.tv_nsec / 1000000);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\nСтан виделок %s\n", fork_state);
    fflush(stdout);
}

#define LOG(...) do {                     \
        pthread_mutex_lock(&log_lock);    \
        log_locked(__VA_ARGS__);          \
        pthread_mutex_unlock(&log_lock);  \
    } while (0)

static void msleep(int ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static int rnd(unsigned int *seed, int lo, int hi)
{
    return lo + rand_r(seed) % (hi - lo + 1);
}

static const char *side(int p, int f)
{
    return f == p ? "ліву" : "праву";
}

/* Взяти виделку f до крайнього терміну deadline */
static bool take_fork(int p, int f, const struct timespec *deadline)
{
    int err = pthread_mutex_trylock(&forks[f]);
    if (err == EBUSY) {
        LOG("Філософ %d не зміг узяти виделку %d (%s), чекає.",
            p + 1, f + 1, side(p, f));
        err = pthread_mutex_timedlock(&forks[f], deadline);
    }
    if (err == ETIMEDOUT)
        return false;
    if (err != 0) {
        fprintf(stderr, "mutex: %s\n", strerror(err));
        exit(EXIT_FAILURE);
    }
    pthread_mutex_lock(&log_lock);
    fork_state[f] = 'X';
    log_locked("Філософ %d узяв виделку %d (%s).", p + 1, f + 1, side(p, f));
    pthread_mutex_unlock(&log_lock);
    return true;
}

static void put_fork(int p, int f)
{
    /* стан і м'ютекс змінюються разом, щоб журнал не суперечив сам собі */
    pthread_mutex_lock(&log_lock);
    fork_state[f] = 'O';
    pthread_mutex_unlock(&forks[f]);
    log_locked("Філософ %d поклав виделку %d (%s).", p + 1, f + 1, side(p, f));
    pthread_mutex_unlock(&log_lock);
}

static void *philosopher(void *arg)
{
    int p = *(int *)arg;
    int left = p, right = (p + 1) % N;
    int first = left, second = right;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(p * 7919 + getpid());

    if (ordered && left > right) {
        first = right;
        second = left;
    }

    while (meals[p] < PORTIONS) {
        LOG("Філософ %d думає.", p + 1);
        msleep(force_deadlock ? THINK_MIN : rnd(&seed, THINK_MIN, THINK_MAX));

        struct timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_sec += PATIENCE / 1000;
        deadline.tv_nsec += (PATIENCE % 1000) * 1000000L;
        if (deadline.tv_nsec >= 1000000000L) {
            deadline.tv_sec++;
            deadline.tv_nsec -= 1000000000L;
        }

        if (!take_fork(p, first, &deadline))
            goto sleep_forever;
        if (force_deadlock)
            msleep(500);
        if (!take_fork(p, second, &deadline)) {
            put_fork(p, first);
            goto sleep_forever;
        }

        LOG("Філософ %d почав їсти (порція %d з %d).", p + 1, meals[p] + 1, PORTIONS);
        msleep(rnd(&seed, EAT_MIN, EAT_MAX));
        meals[p]++;
        LOG("Філософ %d закінчив їсти.", p + 1);
        put_fork(p, second);
        put_fork(p, first);
    }
    LOG("Філософ %d: лапша закінчилась.", p + 1);
    return NULL;

sleep_forever:
    asleep[p] = true;
    LOG("Філософ %d не дочекався виделок і заснув.", p + 1);
    return NULL;
}

int main(int argc, char *argv[])
{
    pthread_t th[N];
    int id[N];

    if (argc > 1) {
        ordered = strcmp(argv[1], "ordered") == 0;
        force_deadlock = strcmp(argv[1], "deadlock") == 0;
        if (!ordered && !force_deadlock) {
            fprintf(stderr, "Використання: %s [ordered|deadlock]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    for (int i = 0; i < N; i++)
        pthread_mutex_init(&forks[i], NULL);
    for (int i = 0; i < N; i++) {
        id[i] = i;
        int err = pthread_create(&th[i], NULL, philosopher, &id[i]);
        if (err != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(err));
            return EXIT_FAILURE;
        }
    }
    for (int i = 0; i < N; i++)
        pthread_join(th[i], NULL);

    printf("\n--- Підсумок ---\n");
    for (int i = 0; i < N; i++)
        printf("Філософ %d: порцій %d з %d%s\n", i + 1, meals[i], PORTIONS,
               asleep[i] ? ", заснув" : "");

    for (int i = 0; i < N; i++)
        pthread_mutex_destroy(&forks[i]);
    return EXIT_SUCCESS;
}