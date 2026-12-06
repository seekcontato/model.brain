/* scheduler.h - Agendador de tarefas (Etapa 1/17 do plano).
 * Processa as redes em lotes com fila de mensagens; nao cria uma
 * thread por neuronio. */
#ifndef CEREBRO_SCHEDULER_H
#define CEREBRO_SCHEDULER_H

#include <stddef.h>

typedef void (*TaskFn)(void *arg);

typedef struct {
    TaskFn fn;
    void *arg;
    char name[64];
} Task;

typedef struct Scheduler Scheduler;

Scheduler *scheduler_create(unsigned int capacity);
void scheduler_destroy(Scheduler *s);
/* Enfileira uma tarefa; devolve 1 se ok, 0 se a fila esta cheia. */
int scheduler_submit(Scheduler *s, TaskFn fn, void *arg, const char *name);
/* Executa todas as tarefas enfileiradas, em ordem. Devolve quantas rodou. */
unsigned int scheduler_run_all(Scheduler *s);
/* Quantas tarefas estao esperando. */
unsigned int scheduler_pending(const Scheduler *s);
#endif
