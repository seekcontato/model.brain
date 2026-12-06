/* plasticity.h - Plasticidade sinaptica (Etapa 6). Regra de Hebb:
 * neuronios que disparam juntos fortalecem sua conexao. */
#ifndef CEREBRO_PLASTICITY_H
#define CEREBRO_PLASTICITY_H

#include "core/neural_network.h"

/* Aplica a regra de Hebb em uma sinapse especifica. */
void plasticity_hebbian(NeuralNetwork *net, unsigned long source_id,
                        unsigned long target_id, float delta);
/* Aplica plasticidade em toda a rede: pares ativos juntos se fortalecem,
 * pares inativos se enfraquecem levemente. */
void plasticity_apply(NeuralNetwork *net, float learn_rate);
#endif
