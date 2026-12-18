/* Fixture local de testes: escreve exatamente o formato nativo legado v1.
 * Não faz parte da API de produção e serve para garantir que o loader antigo
 * continue disponível após a gravação migrar para v2. */
#ifndef TESTS_LEGACY_NETWORK_FIXTURE_H
#define TESTS_LEGACY_NETWORK_FIXTURE_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "core/neural_network.h"
#include "storage/neural_storage.h"

static int test_write_legacy_network_v1(const NeuralNetwork *net,
                                        const char *path)
{
    static const char magic[] = "CBRAIN";
    uint32_t version = NEURAL_STORAGE_LEGACY_VERSION;
    uint32_t id;
    uint32_t neuron_count;
    uint32_t synapse_count;
    char name[64];
    FILE *f;
    int ok;

    if (net == NULL || path == NULL ||
        (net->neuron_count > 0 && net->neurons == NULL) ||
        (net->synapse_count > 0 && net->synapses == NULL)) {
        return 0;
    }
    id = (uint32_t)net->id;
    neuron_count = (uint32_t)net->neuron_count;
    synapse_count = (uint32_t)net->synapse_count;
    memset(name, 0, sizeof name);
    memcpy(name, net->name, sizeof name - 1u);
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(magic, 1, 6, f) == 6 &&
         fwrite(&version, sizeof version, 1, f) == 1 &&
         fwrite(&id, sizeof id, 1, f) == 1 &&
         fwrite(name, 1, sizeof name, f) == sizeof name &&
         fwrite(&neuron_count, sizeof neuron_count, 1, f) == 1 &&
         fwrite(&synapse_count, sizeof synapse_count, 1, f) == 1 &&
         (neuron_count == 0 ||
          fwrite(net->neurons, sizeof *net->neurons, neuron_count, f) ==
              neuron_count) &&
         (synapse_count == 0 ||
          fwrite(net->synapses, sizeof *net->synapses, synapse_count, f) ==
              synapse_count);
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

#endif
