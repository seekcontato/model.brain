/* Testes do formato de armazenamento neural portátil v2 e leitura v1. */
#define _POSIX_C_SOURCE 200809L

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/neural_network.h"
#include "storage/neural_storage.h"
#include "legacy_network_fixture.h"

static unsigned int total = 0;
static unsigned int passed = 0;

#define CHECK(condition) do { \
    total++; \
    if (condition) { \
        passed++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #condition, __LINE__); \
    } \
} while (0)

static NeuralNetwork *criar_amostra(void)
{
    NeuralNetwork *net = network_create(0x01020304u, "portable", 8);
    unsigned long first;
    unsigned long second;

    if (net == NULL || network_add_neuron(net, SPEC_MOTOR) == 0 ||
        network_add_neuron(net, SPEC_LEXICAL) == 0) {
        network_destroy(net);
        return NULL;
    }
    if (!network_add_synapse(net, net->neurons[0].id,
                             net->neurons[1].id, -0.5f)) {
        network_destroy(net);
        return NULL;
    }
#if ULONG_MAX > UINT32_MAX
    first = (unsigned long)UINT64_C(0x0102030405060708);
    second = (unsigned long)UINT64_C(0x1112131415161718);
#else
    first = (unsigned long)UINT32_C(0x01020304);
    second = (unsigned long)UINT32_C(0x11121314);
#endif
    net->neurons[0].id = first;
    net->neurons[0].activation = 0.25f;
    net->neurons[0].potential = -0.125f;
    net->neurons[0].energy = 0.75f;
    net->neurons[0].importance = 0.625f;
    net->neurons[0].age = 0x11223344u;
    net->neurons[0].region_id = 0x55667788u;
    net->neurons[0].alive = 1;
    net->neurons[0].plasticity = 0.875f;
    net->neurons[0].specialization = SPEC_MOTOR;
    net->neurons[1].id = second;
    net->neurons[1].activation = -0.5f;
    net->neurons[1].potential = 0.0625f;
    net->neurons[1].energy = 0.375f;
    net->neurons[1].importance = 0.5f;
    net->neurons[1].age = 0x01020304u;
    net->neurons[1].region_id = 0x10203040u;
    net->neurons[1].alive = 0;
    net->neurons[1].plasticity = 0.25f;
    net->neurons[1].specialization = SPEC_LEXICAL;
    net->next_neuron_id = second + 1ul;
    net->synapses[0].source_id = first;
    net->synapses[0].target_id = second;
    net->synapses[0].strength = 0.375f;
    net->synapses[0].learning_rate = 0.0625f;
    net->synapses[0].activations = 0x01020304ul;
    net->synapses[0].active = 1;
    return net;
}

static int criar_arquivo_temporario(char *path)
{
    int fd = mkstemp(path);

    if (fd < 0) {
        return 0;
    }
    return close(fd) == 0;
}

static unsigned char *ler_fixture(const char *path, size_t *length)
{
    FILE *f;
    long end;
    unsigned char *bytes;
    int ok;

    if (path == NULL || length == NULL) {
        return NULL;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (end = ftell(f)) < 0 ||
        (uintmax_t)end > SIZE_MAX || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    bytes = malloc(end == 0 ? 1u : (size_t)end);
    if (bytes == NULL) {
        fclose(f);
        return NULL;
    }
    ok = fread(bytes, 1, (size_t)end, f) == (size_t)end;
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        free(bytes);
        return NULL;
    }
    *length = (size_t)end;
    return bytes;
}

static int gravar_prefixo(const char *path, const unsigned char *bytes,
                          size_t length)
{
    FILE *f;
    int ok;

    if (path == NULL || bytes == NULL) {
        return 0;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(bytes, 1, length, f) == length;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static void testar_todos_prefixos_truncados(const char *path)
{
    unsigned char *fixture;
    size_t length = 0;
    size_t cut;

    fixture = ler_fixture(path, &length);
    CHECK(fixture != NULL && length > 0);
    if (fixture == NULL) {
        return;
    }
    for (cut = 0; cut < length; cut++) {
        int gravou = gravar_prefixo(path, fixture, cut);

        CHECK(gravou == 1);
        if (!gravou) {
            break;
        }
        CHECK(neural_storage_load(path) == NULL);
    }
    free(fixture);
}

static int regravar_prefixo(const char *path, size_t length)
{
    unsigned char prefix[86];
    FILE *f;
    int ok;

    if (path == NULL || length > sizeof prefix) {
        return 0;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    ok = fread(prefix, 1, length, f) == length;
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        return 0;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(prefix, 1, length, f) == length;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static int set_v2_counts(const char *path, uint32_t neurons,
                         uint32_t synapses)
{
    unsigned char bytes[4];
    FILE *f = fopen(path, "r+b");
    unsigned int i;
    int ok = 0;

    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < 4u; i++) {
        bytes[i] = (unsigned char)(neurons >> (8u * i));
    }
    ok = fseek(f, 78L, SEEK_SET) == 0 &&
         fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    for (i = 0; i < 4u; i++) {
        bytes[i] = (unsigned char)(synapses >> (8u * i));
    }
    if (ok) {
        ok = fseek(f, 82L, SEEK_SET) == 0 &&
             fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static int set_v1_counts(const char *path, uint32_t neurons,
                         uint32_t synapses)
{
    FILE *f = fopen(path, "r+b");
    int ok;

    if (f == NULL) {
        return 0;
    }
    ok = fseek(f, 78L, SEEK_SET) == 0 &&
         fwrite(&neurons, sizeof neurons, 1, f) == 1 &&
         fseek(f, 82L, SEEK_SET) == 0 &&
         fwrite(&synapses, sizeof synapses, 1, f) == 1;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static int append_extra_byte(const char *path)
{
    const unsigned char byte = 0xa5u;
    FILE *f = fopen(path, "ab");
    int ok;

    if (f == NULL) {
        return 0;
    }
    ok = fwrite(&byte, 1, 1, f) == 1;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static int bytes_v2_canonicos(const char *path, unsigned long first_id)
{
    unsigned char header[98];
    unsigned char expected_id[8];
    FILE *f = fopen(path, "rb");
    unsigned int i;
    int ok = 0;
    uint64_t id64 = (uint64_t)first_id;

    if (f == NULL) {
        return 0;
    }
    if (fread(header, 1, sizeof header, f) != sizeof header) {
        fclose(f);
        return 0;
    }
    fclose(f);
    for (i = 0; i < sizeof expected_id; i++) {
        expected_id[i] = (unsigned char)(id64 >> (8u * i));
    }
    ok = memcmp(header, "CBRAIN", 6) == 0 &&
         header[6] == 2 && header[7] == 0 &&
         header[8] == 0 && header[9] == 0 &&
         header[10] == 4 && header[11] == 3 &&
         header[12] == 2 && header[13] == 1 &&
         header[78] == 2 && header[79] == 0 &&
         header[80] == 0 && header[81] == 0 &&
         header[82] == 1 && header[83] == 0 &&
         header[84] == 0 && header[85] == 0 &&
         memcmp(header + 86, expected_id, sizeof expected_id) == 0 &&
         header[94] == 0 && header[95] == 0 &&
         header[96] == 0x80 && header[97] == 0x3e;
    return ok;
}

static void comparar_redes(const NeuralNetwork *expected,
                           const NeuralNetwork *actual)
{
    unsigned int i;

    CHECK(actual != NULL);
    if (actual == NULL) {
        return;
    }
    CHECK(actual->id == expected->id);
    CHECK(strcmp(actual->name, expected->name) == 0);
    CHECK(actual->neuron_count == expected->neuron_count);
    CHECK(actual->synapse_count == expected->synapse_count);
    CHECK(actual->next_neuron_id == expected->next_neuron_id);
    for (i = 0; i < expected->neuron_count; i++) {
        const Neuron *a = &expected->neurons[i];
        const Neuron *b = &actual->neurons[i];

        CHECK(b->id == a->id);
        CHECK(b->activation == a->activation);
        CHECK(b->potential == a->potential);
        CHECK(b->energy == a->energy);
        CHECK(b->importance == a->importance);
        CHECK(b->age == a->age);
        CHECK(b->region_id == a->region_id);
        CHECK(b->alive == a->alive);
        CHECK(b->plasticity == a->plasticity);
        CHECK(b->specialization == a->specialization);
    }
    for (i = 0; i < expected->synapse_count; i++) {
        const Synapse *a = &expected->synapses[i];
        const Synapse *b = &actual->synapses[i];

        CHECK(b->source_id == a->source_id);
        CHECK(b->target_id == a->target_id);
        CHECK(b->weight == a->weight);
        CHECK(b->strength == a->strength);
        CHECK(b->learning_rate == a->learning_rate);
        CHECK(b->activations == a->activations);
        CHECK(b->active == a->active);
    }
}

int main(void)
{
    char path_v2[] = "./neural_storage_v2_XXXXXX";
    char path_v1[] = "./neural_storage_v1_XXXXXX";
    NeuralNetwork *source = criar_amostra();
    NeuralNetwork *loaded = NULL;
    int temp_v2 = criar_arquivo_temporario(path_v2);
    int temp_v1 = criar_arquivo_temporario(path_v1);

    CHECK(NEURAL_STORAGE_VERSION == 2);
    CHECK(NEURAL_STORAGE_LEGACY_VERSION == 1);
    CHECK(source != NULL);
    CHECK(temp_v2 == 1);
    CHECK(temp_v1 == 1);
    if (source == NULL || !temp_v2 || !temp_v1) {
        goto cleanup;
    }

    CHECK(neural_storage_save(source, path_v2) == 1);
    CHECK(bytes_v2_canonicos(path_v2, source->neurons[0].id) == 1);
    loaded = neural_storage_load(path_v2);
    comparar_redes(source, loaded);
    network_destroy(loaded);
    loaded = NULL;
    CHECK(neural_storage_load_limited(path_v2, 1, 1) == NULL);
    CHECK(neural_storage_load_limited(path_v2, 2, 0) == NULL);

    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    loaded = neural_storage_load(path_v1);
    comparar_redes(source, loaded);
    network_destroy(loaded);
    loaded = NULL;
    CHECK(neural_storage_load_limited(path_v1, 1, 1) == NULL);
    CHECK(neural_storage_load_limited(path_v1, 2, 0) == NULL);

    /* Cabeçalho v2 incompleto e payload truncado apesar de a contagem
     * declarada estar dentro do teto genérico devem falhar antes da carga. */
    CHECK(neural_storage_save(source, path_v2) == 1);
    CHECK(regravar_prefixo(path_v2, 85u) == 1);
    CHECK(neural_storage_load(path_v2) == NULL);
    CHECK(neural_storage_save(source, path_v2) == 1);
    CHECK(set_v2_counts(path_v2, 1000000u, 0u) == 1);
    CHECK(regravar_prefixo(path_v2, 86u) == 1);
    CHECK(neural_storage_load_limited(path_v2, 1000000u, 1000000u) == NULL);
    CHECK(neural_storage_save(source, path_v2) == 1);
    CHECK(set_v2_counts(path_v2, UINT32_MAX, 0u) == 1);
    CHECK(neural_storage_load(path_v2) == NULL);
    CHECK(neural_storage_save(source, path_v2) == 1);
    CHECK(append_extra_byte(path_v2) == 1);
    CHECK(neural_storage_load(path_v2) == NULL);

    /* A mesma bateria cobre o cabeçalho nativo v1 sem alterar o round-trip
     * legado normal exercitado acima. */
    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    CHECK(regravar_prefixo(path_v1, 85u) == 1);
    CHECK(neural_storage_load(path_v1) == NULL);
    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    CHECK(set_v1_counts(path_v1, 1000000u, 0u) == 1);
    CHECK(regravar_prefixo(path_v1, 86u) == 1);
    CHECK(neural_storage_load_limited(path_v1, 1000000u, 1000000u) == NULL);
    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    CHECK(set_v1_counts(path_v1, UINT32_MAX, 0u) == 1);
    CHECK(neural_storage_load(path_v1) == NULL);
    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    CHECK(append_extra_byte(path_v1) == 1);
    CHECK(neural_storage_load(path_v1) == NULL);

    /* Cada prefixo estritamente menor que um arquivo válido deve falhar,
     * inclusive truncamentos no meio de campos ou de registros. */
    CHECK(neural_storage_save(source, path_v2) == 1);
    testar_todos_prefixos_truncados(path_v2);
    CHECK(test_write_legacy_network_v1(source, path_v1) == 1);
    testar_todos_prefixos_truncados(path_v1);

cleanup:
    network_destroy(loaded);
    network_destroy(source);
    unlink(path_v2);
    unlink(path_v1);
    printf("armazenamento neural: %u/%u passaram\n", passed, total);
    return passed == total ? 0 : 1;
}
