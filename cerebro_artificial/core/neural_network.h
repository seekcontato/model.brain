/* neural_network.h - Rede neural: conjunto de neuronios e sinapses (Etapa 1). */
#ifndef CEREBRO_NEURAL_NETWORK_H
#define CEREBRO_NEURAL_NETWORK_H

#include "core/neuron.h"
#include "core/synapse.h"

typedef struct {
    unsigned int id;
    char name[64];
    Neuron *neurons;
    Synapse *synapses;
    unsigned int neuron_count;
    unsigned int synapse_count;
    unsigned int neuron_capacity;
    unsigned int synapse_capacity;
    unsigned long next_neuron_id;
} NeuralNetwork;

NeuralNetwork *network_create(unsigned int id, const char *name,
                              unsigned int capacity);
void network_destroy(NeuralNetwork *net);
/* Adiciona um neuronio; devolve o id dele ou 0 em caso de erro. */
unsigned long network_add_neuron(NeuralNetwork *net, int specialization);
/* Adiciona uma sinapse; devolve 1 se ok, 0 em caso de erro. */
int network_add_synapse(NeuralNetwork *net, unsigned long source_id,
                        unsigned long target_id, float weight);
/* Busca um neuronio pelo id; NULL se nao existir ou estiver morto. */
Neuron *network_find_neuron(NeuralNetwork *net, unsigned long id);
/* Busca uma sinapse; NULL se nao existir. */
Synapse *network_find_synapse(NeuralNetwork *net, unsigned long source_id,
                              unsigned long target_id);
/* Um passo de propagacao: sinapses ativas transmitem ativacao da origem
 * para o destino e cada neuronio integra seu potencial. */
void network_propagate(NeuralNetwork *net);
/* Injeta um sinal externo em um neuronio. */
int network_inject(NeuralNetwork *net, unsigned long neuron_id, float signal);
/* Quantos neuronios estao vivos. */
unsigned int network_alive_count(const NeuralNetwork *net);
/* Quantos neuronios dispararam no ultimo passo. */
unsigned int network_fired_count(const NeuralNetwork *net);
/* Soma das ativacoes dos neuronios vivos. */
float network_total_activation(const NeuralNetwork *net);
/* Copia profunda dos pesos/forcas (snapshot para aprendizado em 2o plano). */
float *network_snapshot_weights(const NeuralNetwork *net, unsigned int *out_n);
/* Restaura pesos/forcas a partir de um snapshot. */
void network_restore_weights(NeuralNetwork *net, const float *snapshot,
                             unsigned int n);
#endif
