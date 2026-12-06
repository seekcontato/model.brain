/* activity_control.c - Controle de atividade neural (Etapa 7).
 * Limita quantos neuronios ficam ativos por vez, mantendo os mais
 * importantes e desativando os demais. */
#include "metabolism/activity_control.h"

#include <stddef.h>
#include <stdlib.h>

/* Quantos neuronios estao ativos (ativacao > 0.1). */
unsigned int activity_count_active(const NeuralNetwork *net)
{
    unsigned int i;
    unsigned int total = 0;

    if (net == NULL || net->neurons == NULL) {
        return 0;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].alive && net->neurons[i].activation > 0.1f) {
            total++;
        }
    }
    return total;
}

/* Limita os neuronios ativos aos max_active mais importantes:
 * desativa (zera a ativacao) os de menor importancia alem do limite.
 * Devolve quantos ficaram ativos. */
unsigned int activity_limit_active(NeuralNetwork *net, unsigned int max_active)
{
    unsigned int i;
    unsigned int j;
    unsigned int ativos = 0;
    unsigned int *indices = NULL;

    if (net == NULL || net->neurons == NULL) {
        return 0;
    }
    indices = malloc(net->neuron_count * sizeof *indices);
    if (indices == NULL) {
        return activity_count_active(net);
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].alive && net->neurons[i].activation > 0.1f) {
            indices[ativos++] = i;
        }
    }
    /* Ordena os ativos por importancia decrescente (selecao simples). */
    for (i = 0; i < ativos; i++) {
        unsigned int melhor = i;
        for (j = i + 1; j < ativos; j++) {
            if (net->neurons[indices[j]].importance >
                net->neurons[indices[melhor]].importance) {
                melhor = j;
            }
        }
        if (melhor != i) {
            unsigned int tmp = indices[i];
            indices[i] = indices[melhor];
            indices[melhor] = tmp;
        }
    }
    /* Alem do limite, zera a ativacao dos menos importantes. */
    for (i = max_active; i < ativos; i++) {
        net->neurons[indices[i]].activation = 0.0f;
    }
    free(indices);
    return ativos < max_active ? ativos : max_active;
}
