/* experience.c - Experiencias para o aprendizado continuo (Etapa 6).
 * Nem toda conversa e um alvo correto de treino: fatos, hipoteses,
 * previsoes e feedback confirmado sao tipos diferentes. */
#include "learning/experience.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define EXPERIENCE_CAPACIDADE_INICIAL 16

ExperienceLog *experience_log_create(void)
{
    ExperienceLog *log = calloc(1, sizeof *log);
    if (log == NULL) {
        return NULL;
    }
    log->capacity = EXPERIENCE_CAPACIDADE_INICIAL;
    log->items = calloc(log->capacity, sizeof *log->items);
    if (log->items == NULL) {
        free(log);
        return NULL;
    }
    log->count = 0;
    return log;
}

void experience_log_destroy(ExperienceLog *log)
{
    if (log == NULL) {
        return;
    }
    free(log->items);
    free(log);
}

/* Registra uma experiencia. Devolve 1 se ok. */
int experience_add(ExperienceLog *log, const char *text, int kind,
                   float reward, unsigned long tick)
{
    Experience *e;

    if (log == NULL || text == NULL || reward != reward ||
        strlen(text) >= sizeof e->text) {
        return 0;
    }
    if (log->count >= log->capacity) {
        unsigned int nova_capacidade = log->capacity * 2;
        Experience *novos = realloc(log->items,
                                    nova_capacidade * sizeof *novos);
        if (novos == NULL) {
            return 0;
        }
        log->items = novos;
        log->capacity = nova_capacidade;
    }
    e = &log->items[log->count];
    snprintf(e->text, sizeof e->text, "%s", text);
    e->kind = kind;
    /* Recompensa limitada ao intervalo -1.0 a 1.0. */
    if (reward > 1.0f) {
        reward = 1.0f;
    } else if (reward < -1.0f) {
        reward = -1.0f;
    }
    e->reward = reward;
    e->tick = tick;
    log->count++;
    return 1;
}

unsigned int experience_count(const ExperienceLog *log)
{
    if (log == NULL) {
        return 0;
    }
    return log->count;
}

/* Quantas experiencias de feedback confirmado existem. */
unsigned int experience_feedback_count(const ExperienceLog *log)
{
    unsigned int i;
    unsigned int total = 0;

    if (log == NULL) {
        return 0;
    }
    for (i = 0; i < log->count; i++) {
        if (log->items[i].kind == EXP_FEEDBACK) {
            total++;
        }
    }
    return total;
}
