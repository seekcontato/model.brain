/* neural_storage.h - Persistencia binaria versionada de redes (Etapa 10). */
#ifndef CEREBRO_NEURAL_STORAGE_H
#define CEREBRO_NEURAL_STORAGE_H

#include "core/neural_network.h"

#define NEURAL_STORAGE_VERSION 2
#define NEURAL_STORAGE_LEGACY_VERSION 1

/* Salva sempre no formato portátil v2. Devolve 1 se ok. */
int neural_storage_save(const NeuralNetwork *net, const char *path);
/* Carrega v2 portátil ou v1 legado no ABI nativo; devolve NULL se inválido. */
NeuralNetwork *neural_storage_load(const char *path);
/* Variante que recusa contagens acima dos limites antes de alocar. */
NeuralNetwork *neural_storage_load_limited(const char *path,
                                           unsigned int max_neurons,
                                           unsigned int max_synapses);
#endif
