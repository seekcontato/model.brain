/* activity_control.h - Controle de atividade neural (Etapa 7).
 * Limita quantos neuronios ficam ativos por vez. */
#ifndef CEREBRO_ACTIVITY_CONTROL_H
#define CEREBRO_ACTIVITY_CONTROL_H

#include "core/neural_network.h"

/* Limita os neuronios ativos aos max_active mais importantes:
 * desativa (zera a ativacao) os de menor importancia alem do limite.
 * Devolve quantos ficaram ativos. */
unsigned int activity_limit_active(NeuralNetwork *net, unsigned int max_active);
/* Quantos neuronios estao ativos (ativacao > 0.1). */
unsigned int activity_count_active(const NeuralNetwork *net);
#endif
