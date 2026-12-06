/* neural_storage.h - Persistencia binaria versionada de redes (Etapa 10). */
#ifndef CEREBRO_NEURAL_STORAGE_H
#define CEREBRO_NEURAL_STORAGE_H

#include "core/neural_network.h"

#define NEURAL_STORAGE_VERSION 1

/* Salva a rede em arquivo binario versionado. Devolve 1 se ok. */
int neural_storage_save(const NeuralNetwork *net, const char *path);
/* Carrega a rede de um arquivo binario. Devolve a rede ou NULL. */
NeuralNetwork *neural_storage_load(const char *path);
#endif
