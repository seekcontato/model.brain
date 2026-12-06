/* forgetting.c - Esquecimento com protecao (Etapa 3).
 * Enfraquece padroes pouco usados e remove os que caem abaixo do
 * limiar, mas nunca remove padroes importantes
 * (importancia >= 0.8). */
#include "memory/forgetting.h"

#include <stdlib.h>

/* Ciclos sem uso a partir dos quais um padrao e considerado parado. */
#define FORGET_IDLE_TICKS 50UL
/* Quanto a importancia cai a cada rodada de esquecimento. */
#define FORGET_DECAY_AMOUNT 0.05f

unsigned int forgetting_run(DistributedMemory *dm, unsigned long tick,
                            float threshold) {
    unsigned int removidos = 0;
    unsigned int i = 0;

    if (dm == NULL) {
        return 0;
    }
    i = 0;
    while (i < dm->count) {
        Pattern *p = &dm->patterns[i];
        int parado = 0;

        /* Padroes importantes nunca sao esquecidos. */
        if (p->importance >= FORGET_PROTECT_IMPORTANCE) {
            i++;
            continue;
        }
        parado = (tick >= p->last_used) &&
                 (tick - p->last_used > FORGET_IDLE_TICKS);
        if (!parado) {
            i++;
            continue;
        }
        p->importance -= FORGET_DECAY_AMOUNT;
        if (p->importance < 0.0f) {
            p->importance = 0.0f;
        }
        if (p->importance < threshold) {
            /* Remove o padrao: libera e traz o ultimo para o lugar. */
            free(p->neuron_ids);
            free(p->weights);
            dm->count--;
            if (i < dm->count) {
                dm->patterns[i] = dm->patterns[dm->count];
            }
            removidos++;
            /* Nao avanca i: o padrao trazido precisa ser avaliado. */
        } else {
            i++;
        }
    }
    return removidos;
}

void forgetting_protect(DistributedMemory *dm, unsigned long pattern_id) {
    Pattern *p = NULL;

    if (dm == NULL) {
        return;
    }
    p = distmem_find(dm, pattern_id);
    if (p == NULL) {
        return;
    }
    p->importance = 1.0f;
}
