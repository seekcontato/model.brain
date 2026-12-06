/* intention.c - Sistema de intencionalidade (Etapa 9).
 * Intencoes com prioridade, estado, orcamento e limite de execucao,
 * sob um controlador de prioridades com regras de seguranca. */
#include "cognition/intention.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define INTENTION_CAPACIDADE_INICIAL 8

IntentionManager *intention_manager_create(unsigned int max_active)
{
    IntentionManager *im = calloc(1, sizeof *im);

    if (im == NULL) {
        return NULL;
    }
    im->capacity = INTENTION_CAPACIDADE_INICIAL;
    im->items = calloc(im->capacity, sizeof *im->items);
    if (im->items == NULL) {
        free(im);
        return NULL;
    }
    im->count = 0;
    im->next_id = 1;
    im->max_active = max_active;
    return im;
}

void intention_manager_destroy(IntentionManager *im)
{
    if (im == NULL) {
        return;
    }
    free(im->items);
    free(im);
}

/* Quantas intencoes estao ativas (pendentes ou em execucao). */
unsigned int intention_count_active(const IntentionManager *im)
{
    unsigned int i;
    unsigned int total = 0;

    if (im == NULL) {
        return 0;
    }
    for (i = 0; i < im->count; i++) {
        if (im->items[i].state == INTENTION_STATE_PENDING ||
            im->items[i].state == INTENTION_STATE_ACTIVE) {
            total++;
        }
    }
    return total;
}

/* Busca uma intencao pelo id; NULL se nao existir. */
static Intention *buscar_intencao(IntentionManager *im, unsigned long id)
{
    unsigned int i;

    if (im == NULL) {
        return NULL;
    }
    for (i = 0; i < im->count; i++) {
        if (im->items[i].id == id) {
            return &im->items[i];
        }
    }
    return NULL;
}

/* Adiciona uma intencao. Devolve o id ou 0 se recusada (limite atingido). */
unsigned long intention_add(IntentionManager *im, const char *description,
                            unsigned int priority, float budget,
                            unsigned int max_cycles, const char *origin)
{
    Intention *nova;

    if (im == NULL || description == NULL) {
        return 0;
    }
    /* Limite de seguranca: nao aceita mais intencoes ativas que o maximo. */
    if (intention_count_active(im) >= im->max_active) {
        return 0;
    }
    if (im->count >= im->capacity) {
        unsigned int nova_capacidade = im->capacity * 2;
        Intention *novos = realloc(im->items,
                                   nova_capacidade * sizeof *novos);
        if (novos == NULL) {
            return 0;
        }
        im->items = novos;
        im->capacity = nova_capacidade;
    }
    nova = &im->items[im->count];
    nova->id = im->next_id++;
    nova->priority = priority > 10u ? 10u : priority;
    nova->state = INTENTION_STATE_PENDING;
    nova->resource_budget = budget < 0.0f ? 0.0f : budget;
    snprintf(nova->description, sizeof nova->description, "%s", description);
    if (origin != NULL) {
        snprintf(nova->origin, sizeof nova->origin, "%s", origin);
    } else {
        nova->origin[0] = '\0';
    }
    nova->max_cycles = max_cycles;
    nova->cycles_used = 0;
    im->count++;
    return nova->id;
}

/* Proxima intencao a executar (maior prioridade entre as pendentes). */
Intention *intention_next(IntentionManager *im)
{
    unsigned int i;
    Intention *melhor = NULL;

    if (im == NULL) {
        return NULL;
    }
    for (i = 0; i < im->count; i++) {
        Intention *item = &im->items[i];
        if (item->state != INTENTION_STATE_PENDING) {
            continue;
        }
        if (melhor == NULL || item->priority > melhor->priority) {
            melhor = item;
        }
    }
    return melhor;
}

/* Marca uma intencao como concluida. */
void intention_complete(IntentionManager *im, unsigned long id)
{
    Intention *item = buscar_intencao(im, id);

    if (item != NULL) {
        item->state = INTENTION_STATE_DONE;
    }
}

/* Cancela uma intencao. */
void intention_cancel(IntentionManager *im, unsigned long id)
{
    Intention *item = buscar_intencao(im, id);

    if (item != NULL) {
        item->state = INTENTION_STATE_CANCELLED;
    }
}

/* Avanca um ciclo: expira intencoes que estouraram o limite. */
void intention_tick(IntentionManager *im)
{
    unsigned int i;

    if (im == NULL) {
        return;
    }
    for (i = 0; i < im->count; i++) {
        Intention *item = &im->items[i];
        if (item->state != INTENTION_STATE_PENDING &&
            item->state != INTENTION_STATE_ACTIVE) {
            continue;
        }
        item->cycles_used++;
        /* max_cycles == 0 significa sem limite de execucao. */
        if (item->max_cycles > 0 && item->cycles_used >= item->max_cycles) {
            item->state = INTENTION_STATE_CANCELLED;
        }
    }
}
