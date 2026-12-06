/* associative_memory.c - Memoria associativa (Etapa 3).
 * Guarda relacoes entre informacoes (ids). Associacoes sao
 * bidirecionais: ligar A a B tambem liga B a A. */
#include "memory/associative_memory.h"

#include <stdlib.h>

AssociativeMemory *assoc_create(void) {
    AssociativeMemory *am =
        (AssociativeMemory *)calloc(1, sizeof(AssociativeMemory));
    if (am == NULL) {
        return NULL;
    }
    am->capacity = 32;
    am->items = (Association *)calloc(am->capacity,
                                      sizeof(Association));
    if (am->items == NULL) {
        free(am);
        return NULL;
    }
    am->count = 0;
    return am;
}

void assoc_destroy(AssociativeMemory *am) {
    if (am == NULL) {
        return;
    }
    free(am->items);
    free(am);
}

void assoc_add(AssociativeMemory *am, unsigned long a, unsigned long b,
               float strength) {
    unsigned int i = 0;

    if (am == NULL || a == b) {
        return;
    }
    /* Associacao repetida (em qualquer ordem): reforca. */
    for (i = 0; i < am->count; i++) {
        if ((am->items[i].a == a && am->items[i].b == b) ||
            (am->items[i].a == b && am->items[i].b == a)) {
            am->items[i].strength += strength;
            if (am->items[i].strength > 1.0f) {
                am->items[i].strength = 1.0f;
            }
            return;
        }
    }
    if (am->count >= am->capacity) {
        unsigned int nova = am->capacity * 2;
        Association *novo = (Association *)realloc(
            am->items, nova * sizeof(Association));
        if (novo == NULL) {
            return;
        }
        am->items = novo;
        am->capacity = nova;
    }
    am->items[am->count].a = a;
    am->items[am->count].b = b;
    am->items[am->count].strength = strength;
    if (am->items[am->count].strength > 1.0f) {
        am->items[am->count].strength = 1.0f;
    }
    if (am->items[am->count].strength < 0.0f) {
        am->items[am->count].strength = 0.0f;
    }
    am->count++;
}

int assoc_get_related(const AssociativeMemory *am, unsigned long id,
                      unsigned long *out, int max_out) {
    int filled = 0;
    unsigned int i = 0;

    if (am == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    for (i = 0; i < am->count && filled < max_out; i++) {
        unsigned long outro = 0;
        int achou = 0;
        int j = 0;

        if (am->items[i].a == id) {
            outro = am->items[i].b;
            achou = 1;
        } else if (am->items[i].b == id) {
            outro = am->items[i].a;
            achou = 1;
        }
        if (!achou) {
            continue;
        }
        for (j = 0; j < filled; j++) {
            if (out[j] == outro) {
                achou = 0;
                break;
            }
        }
        if (achou) {
            out[filled] = outro;
            filled++;
        }
    }
    return filled;
}

float assoc_strength(const AssociativeMemory *am, unsigned long a,
                     unsigned long b) {
    unsigned int i = 0;

    if (am == NULL) {
        return 0.0f;
    }
    for (i = 0; i < am->count; i++) {
        if ((am->items[i].a == a && am->items[i].b == b) ||
            (am->items[i].a == b && am->items[i].b == a)) {
            return am->items[i].strength;
        }
    }
    return 0.0f;
}

unsigned int assoc_count(const AssociativeMemory *am) {
    if (am == NULL) {
        return 0;
    }
    return am->count;
}

void assoc_restore(AssociativeMemory *am, unsigned long a, unsigned long b,
                   float min_strength) {
    unsigned int i = 0;

    if (am == NULL || a == b) {
        return;
    }
    if (min_strength < 0.0f) {
        min_strength = 0.0f;
    }
    if (min_strength > 1.0f) {
        min_strength = 1.0f;
    }
    for (i = 0; i < am->count; i++) {
        if ((am->items[i].a == a && am->items[i].b == b) ||
            (am->items[i].a == b && am->items[i].b == a)) {
            if (am->items[i].strength < min_strength) {
                am->items[i].strength = min_strength;
            }
            return;
        }
    }
    assoc_add(am, a, b, min_strength);
}
