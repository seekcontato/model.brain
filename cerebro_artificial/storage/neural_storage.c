/* neural_storage.c - Persistencia binaria versionada de redes (Etapa 10).
 * Formato do arquivo:
 *   magic "CBRAIN" (6 bytes, sem terminador)
 *   versao (uint32, NEURAL_STORAGE_VERSION)
 *   id da rede (uint32)
 *   nome da rede (64 bytes)
 *   contagem de neuronios (uint32)
 *   contagem de sinapses (uint32)
 *   neuronios (array de Neuron)
 *   sinapses (array de Synapse)
 * O load valida magic e versao e devolve NULL se o arquivo for invalido.
 * Em pt-BR. */
#include "storage/neural_storage.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NEURAL_STORAGE_MAGIC "CBRAIN"
#define NEURAL_STORAGE_MAGIC_LEN 6
/* Limite de sanidade contra arquivos corrompidos. */
#define NEURAL_STORAGE_MAX_ITEMS 1000000u

/* Salva a rede em arquivo binario versionado. Devolve 1 se ok. */
int neural_storage_save(const NeuralNetwork *net, const char *path)
{
    FILE *f = NULL;
    uint32_t versao = NEURAL_STORAGE_VERSION;
    uint32_t id = 0;
    uint32_t n_neuronios = 0;
    uint32_t n_sinapses = 0;
    char nome[64];

    if (net == NULL || path == NULL) {
        return 0;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    memset(nome, 0, sizeof nome);
    memcpy(nome, net->name, sizeof nome - 1);
    nome[sizeof nome - 1] = '\0';
    id = net->id;
    n_neuronios = net->neuron_count;
    n_sinapses = net->synapse_count;

    if (fwrite(NEURAL_STORAGE_MAGIC, 1, NEURAL_STORAGE_MAGIC_LEN, f) !=
        NEURAL_STORAGE_MAGIC_LEN) {
        fclose(f);
        return 0;
    }
    if (fwrite(&versao, sizeof versao, 1, f) != 1 ||
        fwrite(&id, sizeof id, 1, f) != 1 ||
        fwrite(nome, 1, sizeof nome, f) != sizeof nome ||
        fwrite(&n_neuronios, sizeof n_neuronios, 1, f) != 1 ||
        fwrite(&n_sinapses, sizeof n_sinapses, 1, f) != 1) {
        fclose(f);
        return 0;
    }
    if (n_neuronios > 0 &&
        fwrite(net->neurons, sizeof(Neuron), n_neuronios, f) !=
            n_neuronios) {
        fclose(f);
        return 0;
    }
    if (n_sinapses > 0 &&
        fwrite(net->synapses, sizeof(Synapse), n_sinapses, f) !=
            n_sinapses) {
        fclose(f);
        return 0;
    }
    if (fclose(f) != 0) {
        return 0;
    }
    return 1;
}

/* Carrega a rede de um arquivo binario. Devolve a rede ou NULL. */
NeuralNetwork *neural_storage_load(const char *path)
{
    FILE *f = NULL;
    char magic[NEURAL_STORAGE_MAGIC_LEN];
    uint32_t versao = 0;
    uint32_t id = 0;
    uint32_t n_neuronios = 0;
    uint32_t n_sinapses = 0;
    char nome[64];
    NeuralNetwork *net = NULL;
    unsigned int capacidade = 0;
    unsigned int i = 0;
    unsigned long maior_id = 0;

    if (path == NULL) {
        return NULL;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    if (fread(magic, 1, NEURAL_STORAGE_MAGIC_LEN, f) !=
            NEURAL_STORAGE_MAGIC_LEN ||
        memcmp(magic, NEURAL_STORAGE_MAGIC, NEURAL_STORAGE_MAGIC_LEN) != 0) {
        fclose(f);
        return NULL; /* magic invalido */
    }
    if (fread(&versao, sizeof versao, 1, f) != 1 ||
        versao != NEURAL_STORAGE_VERSION) {
        fclose(f);
        return NULL; /* versao desconhecida */
    }
    if (fread(&id, sizeof id, 1, f) != 1 ||
        fread(nome, 1, sizeof nome, f) != sizeof nome ||
        fread(&n_neuronios, sizeof n_neuronios, 1, f) != 1 ||
        fread(&n_sinapses, sizeof n_sinapses, 1, f) != 1) {
        fclose(f);
        return NULL;
    }
    nome[sizeof nome - 1] = '\0';
    if (n_neuronios > NEURAL_STORAGE_MAX_ITEMS ||
        n_sinapses > NEURAL_STORAGE_MAX_ITEMS) {
        fclose(f);
        return NULL; /* contagens absurdas: arquivo corrompido */
    }
    capacidade = n_neuronios;
    if (capacidade < n_sinapses) {
        capacidade = n_sinapses;
    }
    if (capacidade < 8u) {
        capacidade = 8u;
    }
    net = network_create(id, nome, capacidade);
    if (net == NULL) {
        fclose(f);
        return NULL;
    }
    if (n_neuronios > 0 &&
        fread(net->neurons, sizeof(Neuron), n_neuronios, f) != n_neuronios) {
        network_destroy(net);
        fclose(f);
        return NULL;
    }
    if (n_sinapses > 0 &&
        fread(net->synapses, sizeof(Synapse), n_sinapses, f) != n_sinapses) {
        network_destroy(net);
        fclose(f);
        return NULL;
    }
    fclose(f);
    net->neuron_count = n_neuronios;
    net->synapse_count = n_sinapses;
    for (i = 0; i < n_neuronios; i++) {
        if (net->neurons[i].id > maior_id) {
            maior_id = net->neurons[i].id;
        }
    }
    net->next_neuron_id = maior_id + 1;
    return net;
}
