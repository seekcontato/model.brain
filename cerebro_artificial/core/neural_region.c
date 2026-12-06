/* neural_region.c - Implementacao da regiao de redes (Etapa 1).
 * Em pt-BR. Segue o contrato de core/neural_region.h.
 * A regiao nao e dona das redes: quem as criou e responsavel por
 * destrui-las (a regiao so guarda os ponteiros). */
#include "core/neural_region.h"

#include <stdlib.h>
#include <string.h>

/* Cresce o vetor de redes quando a capacidade acaba. */
static int region_grow(NeuralRegion *reg)
{
    unsigned int nova = reg->network_capacity == 0 ? 8 : reg->network_capacity * 2;
    NeuralNetwork **novo = realloc(reg->networks, nova * sizeof(NeuralNetwork *));
    if (novo == NULL) {
        return 0;
    }
    reg->networks = novo;
    reg->network_capacity = nova;
    return 1;
}

NeuralRegion *region_create(unsigned int id, const char *name)
{
    NeuralRegion *reg = malloc(sizeof(NeuralRegion));
    if (reg == NULL) {
        return NULL;
    }
    reg->id = id;
    if (name != NULL) {
        strncpy(reg->name, name, sizeof(reg->name) - 1);
    } else {
        reg->name[0] = '\0';
    }
    reg->name[sizeof(reg->name) - 1] = '\0';
    reg->network_count = 0;
    reg->network_capacity = 8;
    reg->networks = malloc(reg->network_capacity * sizeof(NeuralNetwork *));
    if (reg->networks == NULL) {
        free(reg);
        return NULL;
    }
    return reg;
}

void region_destroy(NeuralRegion *reg)
{
    if (reg == NULL) {
        return;
    }
    free(reg->networks);
    free(reg);
}

int region_add_network(NeuralRegion *reg, NeuralNetwork *net)
{
    if (reg == NULL || net == NULL) {
        return 0;
    }
    if (region_find_network(reg, net->id) != NULL) {
        return 0; /* rede com esse id ja esta na regiao */
    }
    if (reg->network_count >= reg->network_capacity && !region_grow(reg)) {
        return 0;
    }
    reg->networks[reg->network_count] = net;
    reg->network_count++;
    return 1;
}

NeuralNetwork *region_find_network(NeuralRegion *reg, unsigned int id)
{
    unsigned int i;
    if (reg == NULL) {
        return NULL;
    }
    for (i = 0; i < reg->network_count; i++) {
        if (reg->networks[i]->id == id) {
            return reg->networks[i];
        }
    }
    return NULL;
}

void region_propagate_all(NeuralRegion *reg)
{
    unsigned int i;
    if (reg == NULL) {
        return;
    }
    for (i = 0; i < reg->network_count; i++) {
        network_propagate(reg->networks[i]);
    }
}

int region_send_between(NeuralRegion *reg, unsigned int from_net_id,
                        unsigned long from_neuron, unsigned int to_net_id,
                        unsigned long to_neuron, float signal)
{
    NeuralNetwork *origem_net;
    NeuralNetwork *destino_net;
    Neuron *origem;
    Neuron *destino;
    if (reg == NULL) {
        return 0;
    }
    origem_net = region_find_network(reg, from_net_id);
    destino_net = region_find_network(reg, to_net_id);
    if (origem_net == NULL || destino_net == NULL) {
        return 0;
    }
    origem = network_find_neuron(origem_net, from_neuron);
    destino = network_find_neuron(destino_net, to_neuron);
    if (origem == NULL || destino == NULL) {
        return 0;
    }
    /* O sinal atravessa da rede de origem para a rede de destino. */
    neuron_receive(destino, signal);
    return 1;
}

unsigned int region_total_neurons(const NeuralRegion *reg)
{
    unsigned int i;
    unsigned int total = 0;
    if (reg == NULL) {
        return 0;
    }
    for (i = 0; i < reg->network_count; i++) {
        total += reg->networks[i]->neuron_count;
    }
    return total;
}

unsigned int region_total_synapses(const NeuralRegion *reg)
{
    unsigned int i;
    unsigned int total = 0;
    if (reg == NULL) {
        return 0;
    }
    for (i = 0; i < reg->network_count; i++) {
        total += reg->networks[i]->synapse_count;
    }
    return total;
}
