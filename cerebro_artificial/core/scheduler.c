/* scheduler.c - Implementacao do agendador de tarefas (Etapa 1).
 * Fila circular simples com mutex; execucao sequencial em ordem FIFO.
 * Em pt-BR. Segue o contrato de core/scheduler.h. */
#include "core/scheduler.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct Scheduler {
    Task *tasks;              /* fila circular */
    unsigned int capacity;    /* tamanho maximo da fila */
    unsigned int head;        /* proxima tarefa a executar */
    unsigned int tail;        /* proxima posicao livre */
    unsigned int count;       /* tarefas esperando */
    pthread_mutex_t lock;     /* protege a fila */
};

Scheduler *scheduler_create(unsigned int capacity)
{
    Scheduler *s = malloc(sizeof(Scheduler));
    if (s == NULL) {
        return NULL;
    }
    if (capacity == 0) {
        capacity = 16;
    }
    s->tasks = malloc(capacity * sizeof(Task));
    if (s->tasks == NULL) {
        free(s);
        return NULL;
    }
    s->capacity = capacity;
    s->head = 0;
    s->tail = 0;
    s->count = 0;
    pthread_mutex_init(&s->lock, NULL);
    return s;
}

void scheduler_destroy(Scheduler *s)
{
    if (s == NULL) {
        return;
    }
    pthread_mutex_destroy(&s->lock);
    free(s->tasks);
    free(s);
}

int scheduler_submit(Scheduler *s, TaskFn fn, void *arg, const char *name)
{
    int ok;
    if (s == NULL || fn == NULL) {
        return 0;
    }
    pthread_mutex_lock(&s->lock);
    if (s->count >= s->capacity) {
        ok = 0; /* fila cheia */
    } else {
        Task *t = &s->tasks[s->tail];
        t->fn = fn;
        t->arg = arg;
        if (name != NULL) {
            strncpy(t->name, name, sizeof(t->name) - 1);
        } else {
            t->name[0] = '\0';
        }
        t->name[sizeof(t->name) - 1] = '\0';
        s->tail = (s->tail + 1) % s->capacity;
        s->count++;
        ok = 1;
    }
    pthread_mutex_unlock(&s->lock);
    return ok;
}

unsigned int scheduler_run_all(Scheduler *s)
{
    unsigned int rodadas = 0;
    if (s == NULL) {
        return 0;
    }
    for (;;) {
        Task t;
        pthread_mutex_lock(&s->lock);
        if (s->count == 0) {
            pthread_mutex_unlock(&s->lock);
            break;
        }
        /* Retira a proxima tarefa em ordem FIFO. */
        t = s->tasks[s->head];
        s->head = (s->head + 1) % s->capacity;
        s->count--;
        pthread_mutex_unlock(&s->lock);
        /* Executa fora do mutex, para a tarefa poder enfileirar outras. */
        t.fn(t.arg);
        rodadas++;
    }
    return rodadas;
}

unsigned int scheduler_pending(const Scheduler *s)
{
    unsigned int n;
    Scheduler *mutavel = (Scheduler *)s; /* mutex exige ponteiro nao-const */
    if (s == NULL) {
        return 0;
    }
    pthread_mutex_lock(&mutavel->lock);
    n = s->count;
    pthread_mutex_unlock(&mutavel->lock);
    return n;
}
