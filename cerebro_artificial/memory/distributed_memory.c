/* distributed_memory.c - Memoria distribuida (Etapa 3).
 * Uma lembranca e um padrao distribuido de neuronios e conexoes,
 * nao um registro isolado. A recuperacao usa a sobreposicao entre
 * a pista e o padrao: score = |intersecao| / |padrao|. */
#include "memory/distributed_memory.h"

#include <stdlib.h>
#include <string.h>

DistributedMemory *distmem_create(void) {
    DistributedMemory *dm =
        (DistributedMemory *)calloc(1, sizeof(DistributedMemory));
    if (dm == NULL) {
        return NULL;
    }
    dm->capacity = 32;
    dm->patterns = (Pattern *)calloc(dm->capacity, sizeof(Pattern));
    if (dm->patterns == NULL) {
        free(dm);
        return NULL;
    }
    dm->count = 0;
    dm->next_id = 1;
    return dm;
}

void distmem_destroy(DistributedMemory *dm) {
    unsigned int i = 0;

    if (dm == NULL) {
        return;
    }
    for (i = 0; i < dm->count; i++) {
        free(dm->patterns[i].neuron_ids);
        free(dm->patterns[i].weights);
    }
    free(dm->patterns);
    free(dm);
}

unsigned long distmem_store(DistributedMemory *dm, const char *label,
                            const unsigned long *neuron_ids,
                            const float *weights, unsigned int count,
                            float importance) {
    Pattern *p = NULL;
    unsigned int i = 0;

    if (dm == NULL || neuron_ids == NULL || count == 0) {
        return 0;
    }
    if (dm->count >= dm->capacity) {
        unsigned int nova = dm->capacity * 2;
        Pattern *novo = (Pattern *)realloc(dm->patterns,
                                           nova * sizeof(Pattern));
        if (novo == NULL) {
            return 0;
        }
        dm->patterns = novo;
        dm->capacity = nova;
    }
    p = &dm->patterns[dm->count];
    p->id = dm->next_id;
    dm->next_id++;
    p->neuron_ids = (unsigned long *)malloc(count *
                                            sizeof(unsigned long));
    p->weights = (float *)malloc(count * sizeof(float));
    if (p->neuron_ids == NULL || p->weights == NULL) {
        free(p->neuron_ids);
        free(p->weights);
        p->neuron_ids = NULL;
        p->weights = NULL;
        return 0;
    }
    for (i = 0; i < count; i++) {
        p->neuron_ids[i] = neuron_ids[i];
        p->weights[i] = (weights != NULL) ? weights[i] : 1.0f;
    }
    p->count = count;
    p->importance = importance;
    if (p->importance > 1.0f) {
        p->importance = 1.0f;
    }
    if (p->importance < 0.0f) {
        p->importance = 0.0f;
    }
    p->uses = 0;
    p->last_used = 0;
    if (label != NULL) {
        strncpy(p->label, label, sizeof(p->label) - 1);
        p->label[sizeof(p->label) - 1] = '\0';
    } else {
        p->label[0] = '\0';
    }
    dm->count++;
    return p->id;
}

/* 1 se o neuronio id esta no padrao. */
static int pattern_has_neuron(const Pattern *p, unsigned long id) {
    unsigned int i = 0;
    for (i = 0; i < p->count; i++) {
        if (p->neuron_ids[i] == id) {
            return 1;
        }
    }
    return 0;
}

unsigned long distmem_recall(DistributedMemory *dm,
                             const unsigned long *cue_ids,
                             unsigned int cue_count, float *score) {
    unsigned long melhor_id = 0;
    float melhor_score = 0.0f;
    unsigned int i = 0;

    if (score != NULL) {
        *score = 0.0f;
    }
    if (dm == NULL || cue_ids == NULL || cue_count == 0) {
        return 0;
    }
    for (i = 0; i < dm->count; i++) {
        Pattern *p = &dm->patterns[i];
        unsigned int intersecao = 0;
        unsigned int j = 0;
        float s = 0.0f;

        for (j = 0; j < cue_count; j++) {
            if (pattern_has_neuron(p, cue_ids[j])) {
                intersecao++;
            }
        }
        if (p->count == 0) {
            continue;
        }
        /* score = |intersecao| / |padrao|. */
        s = (float)intersecao / (float)p->count;
        if (s > melhor_score) {
            melhor_score = s;
            melhor_id = p->id;
        }
    }
    if (score != NULL) {
        *score = melhor_score;
    }
    return melhor_id;
}

void distmem_strengthen(DistributedMemory *dm, unsigned long pattern_id,
                        float amount) {
    Pattern *p = NULL;

    if (dm == NULL || amount <= 0.0f) {
        return;
    }
    p = distmem_find(dm, pattern_id);
    if (p == NULL) {
        return;
    }
    p->importance += amount;
    if (p->importance > 1.0f) {
        p->importance = 1.0f;
    }
    p->uses++;
}

Pattern *distmem_find(DistributedMemory *dm, unsigned long id) {
    unsigned int i = 0;

    if (dm == NULL || id == 0) {
        return NULL;
    }
    for (i = 0; i < dm->count; i++) {
        if (dm->patterns[i].id == id) {
            return &dm->patterns[i];
        }
    }
    return NULL;
}

unsigned int distmem_count(const DistributedMemory *dm) {
    if (dm == NULL) {
        return 0;
    }
    return dm->count;
}
