/* cognitive_metabolism.c - Metabolismo cognitivo (Etapa 7).
 * Orcamento computacional simulado (nao energia biologica real). */
#include "metabolism/cognitive_metabolism.h"

#include <stdlib.h>

Metabolism *metabolism_create(float budget, unsigned int max_cycles)
{
    Metabolism *m = calloc(1, sizeof *m);

    if (m == NULL) {
        return NULL;
    }
    m->state = MET_REST;
    m->energy = 1.0f;
    m->budget = budget;
    m->max_cycles = max_cycles;
    m->depth = 1;
    m->cycles_used = 0;
    return m;
}

void metabolism_destroy(Metabolism *m)
{
    free(m);
}

/* Muda o estado metabolico. */
void metabolism_set_state(Metabolism *m, int state)
{
    if (m == NULL) {
        return;
    }
    if (state < MET_REST || state > MET_RECOVERY) {
        return;
    }
    m->state = state;
}

/* Gasta energia; devolve 1 se havia saldo, 0 se estourou o orcamento. */
int metabolism_spend(Metabolism *m, float amount)
{
    if (m == NULL || amount < 0.0f) {
        return 0;
    }
    if (m->energy < amount) {
        return 0;
    }
    m->energy -= amount;
    m->cycles_used++;
    return 1;
}

/* Recupera energia (repouso/consolidacao). */
void metabolism_recover(Metabolism *m, float amount)
{
    if (m == NULL || amount < 0.0f) {
        return;
    }
    m->energy += amount;
    if (m->energy > 1.0f) {
        m->energy = 1.0f;
    }
}

/* Profundidade adaptativa: complexidade 0.0..1.0 -> profundidade 1..8. */
unsigned int metabolism_adaptive_depth(Metabolism *m, float complexity)
{
    unsigned int profundidade;

    if (m == NULL) {
        return 1;
    }
    if (complexity < 0.0f) {
        complexity = 0.0f;
    } else if (complexity > 1.0f) {
        complexity = 1.0f;
    }
    profundidade = 1u + (unsigned int)(complexity * 7.0f);
    if (profundidade > 8u) {
        profundidade = 8u;
    }
    m->depth = profundidade;
    return profundidade;
}

/* Nome legivel do estado. */
const char *metabolism_state_name(int state)
{
    switch (state) {
        case MET_REST: return "repouso";
        case MET_PERCEPTION: return "percepção";
        case MET_CONVERSATION: return "conversação";
        case MET_THOUGHT: return "pensamento";
        case MET_DEEP_THOUGHT: return "pensamento profundo";
        case MET_LEARNING: return "aprendizado";
        case MET_CONSOLIDATION: return "consolidação";
        case MET_RECOVERY: return "recuperação";
        default: return "desconhecido";
    }
}
