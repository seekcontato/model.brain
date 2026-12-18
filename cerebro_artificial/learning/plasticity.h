/* plasticity.h - Plasticidade sinaptica (Etapa 6). Regra de Hebb:
 * neuronios que disparam juntos fortalecem sua conexao. */
#ifndef CEREBRO_PLASTICITY_H
#define CEREBRO_PLASTICITY_H

#include "core/neural_network.h"

typedef struct {
    unsigned long source_id;
    unsigned long target_id;
} ContentConnection;

/* Aplica a regra de Hebb em uma sinapse especifica. */
void plasticity_hebbian(NeuralNetwork *net, unsigned long source_id,
                        unsigned long target_id, float delta);
/* Aplica plasticidade em toda a rede: pares ativos juntos se fortalecem ou
 * enfraquecem conforme o sinal; pares inativos decaem com taxa positiva e
 * ficam neutros com taxa negativa. Taxa zero e um no-op. */
void plasticity_apply(NeuralNetwork *net, float learn_rate);
/* Atualiza apenas as conexoes listadas e coativas; pares fora da lista
 * nao sofrem reforco nem decaimento. Pares repetidos sao aplicados uma vez. */
unsigned int plasticity_apply_associated(NeuralNetwork *net,
                                         const ContentConnection *connections,
                                         unsigned int connection_count,
                                         float learn_rate);
#endif
