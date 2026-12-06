/* intention.h - Sistema de intencionalidade (Etapa 9).
 * Intencoes com prioridade, estado, orcamento e limite de execucao,
 * sob um controlador de prioridades com regras de seguranca. */
#ifndef CEREBRO_INTENTION_H
#define CEREBRO_INTENTION_H

#define INTENTION_STATE_PENDING   0
#define INTENTION_STATE_ACTIVE    1
#define INTENTION_STATE_DONE      2
#define INTENTION_STATE_CANCELLED 3

typedef struct {
    unsigned long id;
    unsigned int priority;   /* 0..10, maior = mais importante */
    unsigned int state;      /* INTENTION_STATE_* */
    float resource_budget;   /* orcamento em unidades de energia */
    char description[128];
    char origin[64];         /* contexto de origem */
    unsigned int max_cycles; /* limite de execucao */
    unsigned int cycles_used;
} Intention;

typedef struct {
    Intention *items;
    unsigned int count;
    unsigned int capacity;
    unsigned long next_id;
    unsigned int max_active; /* limite de seguranca */
} IntentionManager;

IntentionManager *intention_manager_create(unsigned int max_active);
void intention_manager_destroy(IntentionManager *im);
/* Adiciona uma intencao. Devolve o id ou 0 se recusada (limite atingido). */
unsigned long intention_add(IntentionManager *im, const char *description,
                            unsigned int priority, float budget,
                            unsigned int max_cycles, const char *origin);
/* Proxima intencao a executar (maior prioridade entre as pendentes). */
Intention *intention_next(IntentionManager *im);
/* Marca uma intencao como concluida. */
void intention_complete(IntentionManager *im, unsigned long id);
/* Cancela uma intencao. */
void intention_cancel(IntentionManager *im, unsigned long id);
/* Avanca um ciclo: expira intencoes que estouraram o limite. */
void intention_tick(IntentionManager *im);
unsigned int intention_count_active(const IntentionManager *im);
#endif
