/* plasticity.c - Plasticidade sinaptica (Etapa 6). Regra de Hebb:
 * neuronios que disparam juntos fortalecem sua conexao. */
#include "learning/plasticity.h"

#include <math.h>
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

/* Aplica plasticidade em toda a rede: pares ativos juntos respondem ao
 * sinal da taxa; pares inativos decaem apenas com taxa positiva. */
void plasticity_apply(NeuralNetwork *net, float learn_rate)
{
    unsigned int i;

    if (net == NULL || net->synapses == NULL || learn_rate == 0.0f ||
        learn_rate != learn_rate) {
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
            /* Recompensa positiva: esquecimento leve dos pares inativos.
             * Recompensa negativa nao fortalece pares nao coativos. */
            if (learn_rate < 0.0f) {
                continue;
            }
            delta = -learn_rate * 0.1f;
        }
        s->strength = limitar(s->strength + delta, 0.0f, 1.0f);
        if (learn_rate < 0.0f) {
            /* Penalidade reduz a magnitude do peso, independentemente do
             * sinal, em vez de tornar pesos negativos ainda mais fortes. */
            if (s->weight > 0.0f) {
                s->weight = limitar(s->weight + delta, 0.0f, 1.0f);
            } else if (s->weight < 0.0f) {
                s->weight = limitar(s->weight - delta, -1.0f, 0.0f);
            }
        } else {
            s->weight = limitar(s->weight + delta, -1.0f, 1.0f);
        }
        s->activations++;
    }
}

/* Aplica Hebb apenas às conexoes explicitamente associadas ao conteudo
 * atual. Diferente da plasticidade global, conexoes fora da lista e pares
 * nao coativos nao recebem reforco nem decaimento. */
unsigned int plasticity_apply_associated(NeuralNetwork *net,
                                         const ContentConnection *connections,
                                         unsigned int connection_count,
                                         float learn_rate)
{
    unsigned int i;
    unsigned int applied = 0;

    if (net == NULL || connections == NULL || connection_count == 0 ||
        learn_rate == 0.0f || !isfinite(learn_rate)) {
        return 0;
    }
    for (i = 0; i < connection_count; i++) {
        Synapse *synapse;
        Neuron *source;
        Neuron *target;
        float delta;
        unsigned int j;
        int duplicate = 0;

        for (j = 0; j < i; j++) {
            if (connections[j].source_id == connections[i].source_id &&
                connections[j].target_id == connections[i].target_id) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        synapse = buscar_sinapse(net, connections[i].source_id,
                                 connections[i].target_id);
        if (synapse == NULL || !synapse->active) {
            continue;
        }
        source = buscar_neuronio(net, connections[i].source_id);
        target = buscar_neuronio(net, connections[i].target_id);
        if (source == NULL || target == NULL || source->activation <= 0.5f ||
            target->activation <= 0.5f) {
            continue;
        }

        delta = learn_rate * source->activation * target->activation;
        synapse->strength = limitar(synapse->strength + delta, 0.0f, 1.0f);
        if (learn_rate < 0.0f) {
            if (synapse->weight > 0.0f) {
                synapse->weight = limitar(synapse->weight + delta,
                                          0.0f, 1.0f);
            } else if (synapse->weight < 0.0f) {
                synapse->weight = limitar(synapse->weight - delta,
                                          -1.0f, 0.0f);
            }
        } else {
            synapse->weight = limitar(synapse->weight + delta,
                                      -1.0f, 1.0f);
        }
        synapse->activations++;
        applied++;
    }
    return applied;
}
