/* neural_death.h - Morte/poda neural (Etapa 8).
 * Remocao gradual, preservando conhecimento importante. */
#ifndef CEREBRO_NEURAL_DEATH_H
#define CEREBRO_NEURAL_DEATH_H

#include "core/neural_network.h"

/* Avalia um neuronio: 1 se e candidato a poda (pouco uso, baixa
 * importancia, sem padroes importantes). */
int neural_death_evaluate(const NeuralNetwork *net, unsigned long neuron_id,
                          float min_importance);
/* Poda neuronios candidatos (marca como mortos, sem apagar a estrutura).
 * Devolve quantos foram podados. */
unsigned int neural_death_prune(NeuralNetwork *net, float min_importance);
#endif
