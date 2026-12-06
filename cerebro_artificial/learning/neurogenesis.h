/* neurogenesis.h - Nascimento de neuronios (Etapa 8). */
#ifndef CEREBRO_NEUROGENESIS_H
#define CEREBRO_NEUROGENESIS_H

#include "core/neural_network.h"

/* Estima a demanda por novos neuronios (0.0 a 1.0): alta quando muitos
 * neuronios estao saturados ou a rede nao representa bem os estimulos. */
float neurogenesis_demand(const NeuralNetwork *net);
/* Cria um neuronio novo se a demanda justificar e houver capacidade.
 * Devolve o id do novo neuronio ou 0. */
unsigned long neurogenesis_maybe(NeuralNetwork *net, float demand_threshold,
                                 int specialization);
#endif
