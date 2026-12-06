/* limits.c - Limites de seguranca e estabilidade (Etapa 10).
 * Implementacao trivial conforme security/limits.h.
 * Em pt-BR. */
#include "security/limits.h"

#include <stddef.h>

/* Limites padrao para a primeira versao (pequena e segura). */
Limits limits_default(void)
{
    Limits l;

    l.max_neurons = 10000;
    l.max_synapses = 100000;
    l.max_ram_mb = 512;
    l.max_thought_cycles = 100;
    l.max_intentions = 10;
    return l;
}

/* 1 se a contagem de neuronios esta dentro do limite. */
int limits_check_neurons(const Limits *l, unsigned int count)
{
    if (l == NULL) {
        return 0;
    }
    return count <= l->max_neurons ? 1 : 0;
}

/* 1 se a contagem de sinapses esta dentro do limite. */
int limits_check_synapses(const Limits *l, unsigned int count)
{
    if (l == NULL) {
        return 0;
    }
    return count <= l->max_synapses ? 1 : 0;
}

/* 1 se os ciclos de pensamento estao dentro do limite. */
int limits_check_cycles(const Limits *l, unsigned int cycles)
{
    if (l == NULL) {
        return 0;
    }
    return cycles <= l->max_thought_cycles ? 1 : 0;
}
