/* plasticity.c - Plasticidade sinaptica (Etapa 6). Regra de Hebb:
 * neuronios que disparam juntos fortalecem sua conexao. */
#include "learning/plasticity.h"

#include <stddef.h>

/* Limita um valor ao intervalo [minimo, maximo]. */
static float limitar(float valor, float minimo, float maximo)
{
    if (valor < minimo) {
        return minimo;
    }
    if (valor > maximo) {
        return maximo;
    }
    return valor;
}

/* Busca um neuronio vivo pelo id; NULL se nao existir ou estiver morto. */
static Neuron *buscar_neuronio(NeuralNetwork *net, unsigned long id)
{
    unsigned int i;

    if (net == NULL || net->neurons == NULL) {
        return NULL;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id == id && net->neurons[i].alive) {
            return &net->neurons[i];
        }
    }
    return NULL;
}

/* Busca uma sinapse pelo par origem/destino; NULL se nao existir. */
static Synapse *buscar_sinapse(NeuralNetwork *net, unsigned long origem,
                               unsigned long destino)
{
    unsigned int i;

    if (net == NULL || net->synapses == NULL) {
        return NULL;
    }
    for (i = 0; i < net->synapse_count; i++) {
        if (net->synapses[i].source_id == origem &&
            net->synapses[i].target_id == destino) {
            return &net->synapses[i];
        }
    }
    return NULL;
}

/* Aplica a regra de Hebb em uma sinapse especifica. */
void plasticity_hebbian(NeuralNetwork *net, unsigned long source_id,
                        unsigned long target_id, float delta)
{
    Synapse *s = buscar_sinapse(net, source_id, target_id);

    if (s == NULL) {
        return;
    }
    s->strength = limitar(s->strength + delta, 0.0f, 1.0f);
    s->weight = limitar(s->weight + delta, -1.0f, 1.0f);
    s->activations++;
}

/* Aplica plasticidade em toda a rede: pares ativos juntos se fortalecem,
 * pares inativos se enfraquecem levemente. */
void plasticity_apply(NeuralNetwork *net, float learn_rate)
{
    unsigned int i;

    if (net == NULL || net->synapses == NULL) {
        return;
    }
    for (i = 0; i < net->synapse_count; i++) {
        Synapse *s = &net->synapses[i];
        Neuron *origem;
        Neuron *destino;
        float delta;

        if (!s->active) {
            continue;
        }
        origem = buscar_neuronio(net, s->source_id);
        destino = buscar_neuronio(net, s->target_id);
        if (origem == NULL || destino == NULL) {
            continue;
        }
        if (origem->activation > 0.5f && destino->activation > 0.5f) {
            /* Dispararam juntos: fortalece (regra de Hebb). */
            delta = learn_rate * origem->activation * destino->activation;
        } else {
            /* Par inativo: enfraquece levemente (esquecimento). */
            delta = -learn_rate * 0.1f;
        }
        s->strength = limitar(s->strength + delta, 0.0f, 1.0f);
        s->weight = limitar(s->weight + delta, -1.0f, 1.0f);
        s->activations++;
    }
}
