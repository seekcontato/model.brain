/* neural_network.c - Implementacao da rede neural (Etapa 1).
 * Em pt-BR. Segue o contrato de core/neural_network.h. */
#include "core/neural_network.h"

#include <stdlib.h>
#include <string.h>

/* Busca interna: devolve o neuronio mesmo que esteja morto (NULL se nao
 * existir). A versao publica network_find_neuron esconde os mortos. */
static Neuron *network_find_any(NeuralNetwork *net, unsigned long id)
{
    unsigned int i;
    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id == id) {
            return &net->neurons[i];
        }
    }
    return NULL;
}

/* Cresce o vetor de neuronios quando a capacidade acaba. */
static int network_grow_neurons(NeuralNetwork *net)
{
    unsigned int nova = net->neuron_capacity == 0 ? 8 : net->neuron_capacity * 2;
    Neuron *novo = realloc(net->neurons, nova * sizeof(Neuron));
    if (novo == NULL) {
        return 0;
    }
    net->neurons = novo;
    net->neuron_capacity = nova;
    return 1;
}

/* Cresce o vetor de sinapses quando a capacidade acaba. */
static int network_grow_synapses(NeuralNetwork *net)
{
    unsigned int nova = net->synapse_capacity == 0 ? 8 : net->synapse_capacity * 2;
    Synapse *novo = realloc(net->synapses, nova * sizeof(Synapse));
    if (novo == NULL) {
        return 0;
    }
    net->synapses = novo;
    net->synapse_capacity = nova;
    return 1;
}

NeuralNetwork *network_create(unsigned int id, const char *name,
                              unsigned int capacity)
{
    NeuralNetwork *net = malloc(sizeof(NeuralNetwork));
    if (net == NULL) {
        return NULL;
    }
    net->id = id;
    if (name != NULL) {
        strncpy(net->name, name, sizeof(net->name) - 1);
    } else {
        net->name[0] = '\0';
    }
    net->name[sizeof(net->name) - 1] = '\0';
    net->neuron_count = 0;
    net->synapse_count = 0;
    net->neuron_capacity = capacity == 0 ? 8 : capacity;
    net->synapse_capacity = capacity == 0 ? 8 : capacity;
    net->next_neuron_id = 1; /* id 0 e reservado para erro */
    net->neurons = malloc(net->neuron_capacity * sizeof(Neuron));
    net->synapses = malloc(net->synapse_capacity * sizeof(Synapse));
    if (net->neurons == NULL || net->synapses == NULL) {
        free(net->neurons);
        free(net->synapses);
        free(net);
        return NULL;
    }
    return net;
}

void network_destroy(NeuralNetwork *net)
{
    if (net == NULL) {
        return;
    }
    free(net->neurons);
    free(net->synapses);
    free(net);
}

unsigned long network_add_neuron(NeuralNetwork *net, int specialization)
{
    Neuron n;
    if (net == NULL) {
        return 0;
    }
    if (net->neuron_count >= net->neuron_capacity && !network_grow_neurons(net)) {
        return 0;
    }
    n = neuron_create(net->next_neuron_id, net->id);
    n.specialization = specialization;
    net->neurons[net->neuron_count] = n;
    net->neuron_count++;
    net->next_neuron_id++;
    return n.id;
}

int network_add_synapse(NeuralNetwork *net, unsigned long source_id,
                        unsigned long target_id, float weight)
{
    Neuron *origem;
    Neuron *destino;
    if (net == NULL) {
        return 0;
    }
    origem = network_find_neuron(net, source_id);
    destino = network_find_neuron(net, target_id);
    if (origem == NULL || destino == NULL) {
        return 0;
    }
    if (network_find_synapse(net, source_id, target_id) != NULL) {
        return 0; /* sinapse ja existe */
    }
    if (net->synapse_count >= net->synapse_capacity && !network_grow_synapses(net)) {
        return 0;
    }
    net->synapses[net->synapse_count] = synapse_create(source_id, target_id, weight);
    net->synapse_count++;
    return 1;
}

Neuron *network_find_neuron(NeuralNetwork *net, unsigned long id)
{
    Neuron *n = network_find_any(net, id);
    if (n == NULL || !n->alive) {
        return NULL;
    }
    return n;
}

Synapse *network_find_synapse(NeuralNetwork *net, unsigned long source_id,
                              unsigned long target_id)
{
    unsigned int i;
    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < net->synapse_count; i++) {
        if (net->synapses[i].source_id == source_id &&
            net->synapses[i].target_id == target_id) {
            return &net->synapses[i];
        }
    }
    return NULL;
}

void network_propagate(NeuralNetwork *net)
{
    unsigned int i;
    if (net == NULL) {
        return;
    }
    /* 1) Cada sinapse ativa transmite a ativacao da origem ao destino. */
    for (i = 0; i < net->synapse_count; i++) {
        Synapse *s = &net->synapses[i];
        Neuron *origem;
        Neuron *destino;
        if (!s->active) {
            continue;
        }
        origem = network_find_any(net, s->source_id);
        destino = network_find_any(net, s->target_id);
        if (origem == NULL || destino == NULL) {
            continue;
        }
        if (!origem->alive || !destino->alive) {
            continue;
        }
        destino->potential += origem->activation * s->weight * s->strength;
        synapse_record_activation(s);
    }
    /* 2) Todos os neuronios vivos integram o potencial acumulado. */
    for (i = 0; i < net->neuron_count; i++) {
        neuron_integrate(&net->neurons[i]);
    }
}

int network_inject(NeuralNetwork *net, unsigned long neuron_id, float signal)
{
    Neuron *n;
    if (net == NULL) {
        return 0;
    }
    n = network_find_neuron(net, neuron_id);
    if (n == NULL) {
        return 0;
    }
    neuron_receive(n, signal);
    return 1;
}

unsigned int network_alive_count(const NeuralNetwork *net)
{
    unsigned int i;
    unsigned int vivos = 0;
    if (net == NULL) {
        return 0;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].alive) {
            vivos++;
        }
    }
    return vivos;
}

unsigned int network_fired_count(const NeuralNetwork *net)
{
    unsigned int i;
    unsigned int disparos = 0;
    if (net == NULL) {
        return 0;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (neuron_fired(&net->neurons[i])) {
            disparos++;
        }
    }
    return disparos;
}

float network_total_activation(const NeuralNetwork *net)
{
    unsigned int i;
    float soma = 0.0f;
    if (net == NULL) {
        return 0.0f;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].alive) {
            soma += net->neurons[i].activation;
        }
    }
    return soma;
}

float *network_snapshot_weights(const NeuralNetwork *net, unsigned int *out_n)
{
    unsigned int i;
    float *snap;
    if (out_n != NULL) {
        *out_n = 0;
    }
    if (net == NULL) {
        return NULL;
    }
    if (net->synapse_count == 0) {
        return NULL;
    }
    /* 2 floats por sinapse, em sequencia: peso, forca, peso, forca... */
    snap = malloc(net->synapse_count * 2 * sizeof(float));
    if (snap == NULL) {
        return NULL;
    }
    for (i = 0; i < net->synapse_count; i++) {
        snap[i * 2] = net->synapses[i].weight;
        snap[i * 2 + 1] = net->synapses[i].strength;
    }
    if (out_n != NULL) {
        *out_n = net->synapse_count * 2;
    }
    return snap;
}

void network_restore_weights(NeuralNetwork *net, const float *snapshot,
                             unsigned int n)
{
    unsigned int i;
    if (net == NULL || snapshot == NULL) {
        return;
    }
    /* Restaura na mesma ordem do snapshot: peso, forca por sinapse. */
    for (i = 0; i < net->synapse_count && (i * 2 + 1) < n; i++) {
        net->synapses[i].weight = snapshot[i * 2];
        net->synapses[i].strength = snapshot[i * 2 + 1];
    }
}
