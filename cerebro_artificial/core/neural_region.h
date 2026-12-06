/* neural_region.h - Regiao: grupo de redes especializadas (Etapa 1).
 * As redes mantem suas especializacoes, mas se comunicam. */
#ifndef CEREBRO_NEURAL_REGION_H
#define CEREBRO_NEURAL_REGION_H

#include "core/neural_network.h"

typedef struct {
    unsigned int id;
    char name[64];
    NeuralNetwork **networks;
    unsigned int network_count;
    unsigned int network_capacity;
} NeuralRegion;

NeuralRegion *region_create(unsigned int id, const char *name);
void region_destroy(NeuralRegion *reg);
int region_add_network(NeuralRegion *reg, NeuralNetwork *net);
NeuralNetwork *region_find_network(NeuralRegion *reg, unsigned int id);
/* Propaga um passo em todas as redes da regiao. */
void region_propagate_all(NeuralRegion *reg);
/* Envia o sinal de um neuronio de uma rede para um neuronio de outra rede
 * (comunicacao entre redes). Devolve 1 se ok. */
int region_send_between(NeuralRegion *reg, unsigned int from_net_id,
                        unsigned long from_neuron, unsigned int to_net_id,
                        unsigned long to_neuron, float signal);
unsigned int region_total_neurons(const NeuralRegion *reg);
unsigned int region_total_synapses(const NeuralRegion *reg);
#endif
