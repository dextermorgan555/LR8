#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

#define WORKERS 3
#define LINES   3

typedef struct {
    int id;
    const char *text;
} thread_data_t;

/* Робочий потік: друкує отриманий рядок */
static void *worker(void *arg)
{
    const thread_data_t *data = arg;
    for (int i = 1; i <= LINES; i++) {
        printf("Потік %d: %s (рядок %d)\n", data->id, data->text, i);
        usleep(100000);
    }
    return NULL;
}

/* 4-й потік: нескінченний цикл із випадковою затримкою */
static void *endless(void *arg)
{
    unsigned int seed = (unsigned int)time(NULL);
    (void)arg;
    for (;;) {
        printf("Потік 4 працює і робить затримку...\n");
        sleep(1 + rand_r(&seed) % 3);   /* sleep() - точка скасування */
    }
    return NULL;
}

static void check(int err, const char *what)
{
    if (err != 0) {
        fprintf(stderr, "%s: %s\n", what, strerror(err));
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    pthread_t th[WORKERS], th4;
    thread_data_t data[WORKERS] = {
        {1, "Перше текстове повідомлення"},
        {2, "Друге текстове повідомлення"},
        {3, "Третє текстове повідомлення"},
    };

    for (int i = 0; i < WORKERS; i++)
        check(pthread_create(&th[i], NULL, worker, &data[i]), "pthread_create");
    check(pthread_create(&th4, NULL, endless, NULL), "pthread_create");

    sleep(2);
    printf("\n[Головний потік]: Минуло 2 секунди. "
           "Примусове скасування 4-го потоку (pthread_cancel)...\n");
    check(pthread_cancel(th4), "pthread_cancel");

    for (int i = 0; i < WORKERS; i++)
        check(pthread_join(th[i], NULL), "pthread_join");

    void *status;
    check(pthread_join(th4, &status), "pthread_join");

    printf("\n--- Результат перевірки статусу 4-го потоку ---\n");
    if (status == PTHREAD_CANCELED)
        printf("[УСПІХ]: Статус 4-го потоку дорівнює PTHREAD_CANCELED.\n");
    else
        printf("[УВАГА]: Статус 4-го потоку не дорівнює PTHREAD_CANCELED.\n");
    return EXIT_SUCCESS;
}