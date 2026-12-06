/* neural_death.c - Morte/poda neural (Etapa 8).
 * Remocao gradual, preservando conhecimento importante. */
#include "learning/neural_death.h"

#include <stddef.h>

/* Busca um neuronio pelo id (vivo ou morto); NULL se nao existir. */
static Neuron *buscar_neuronio(NeuralNetwork *net, unsigned long id)
{
    unsigned int i;

    if (net == NULL || net->neurons == NULL) {
        return NULL;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id == id) {
            return &net->neurons[i];
        }
    }
    return NULL;
}

/* Avalia um neuronio: 1 se e candidato a poda (pouco uso, baixa
 * importancia, sem padroes importantes). */
int neural_death_evaluate(const NeuralNetwork *net, unsigned long neuron_id,
                          float min_importance)
{
    const Neuron *n;

    if (net == NULL || net->neurons == NULL) {
        return 0;
    }
    n = buscar_neuronio((NeuralNetwork *)net, neuron_id);
    if (n == NULL || !n->alive) {
        return 0;
    }
    /* Candidato: importancia abaixo do minimo e quase sem ativacao. */
    return (n->importance < min_importance && n->activation < 0.1f) ? 1 : 0;
}

/* Poda neuronios candidatos (marca como mortos, sem apagar a estrutura).
 * Devolve quantos foram podados. */
unsigned int neural_death_prune(NeuralNetwork *net, float min_importance)
{
    unsigned int i;
    unsigned int j;
    unsigned int podados = 0;

    if (net == NULL || net->neurons == NULL) {
        return 0;
    }
    for (i = 0; i < net->neuron_count; i++) {
        Neuron *n = &net->neurons[i];
        if (n->alive && n->importance < min_importance &&
            n->activation < 0.1f) {
            n->alive = 0;
            n->activation = 0.0f;
            podados++;
        }
    }
    /* Desativa as sinapses ligadas aos neuronios podados, sem apaga-las. */
    if (net->synapses != NULL) {
        for (j = 0; j < net->synapse_count; j++) {
            Synapse *s = &net->synapses[j];
            Neuron *origem = buscar_neuronio(net, s->source_id);
            Neuron *destino = buscar_neuronio(net, s->target_id);
            if ((origem != NULL && !origem->alive) ||
                (destino != NULL && !destino->alive)) {
                s->active = 0;
            }
        }
    }
    return podados;
}
