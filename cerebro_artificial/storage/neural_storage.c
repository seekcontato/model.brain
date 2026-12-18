/* neural_storage.c - Persistência de redes neurais versionada.
 *
 * Versão 2 (gravação atual):
 *   magic "CBRAIN" (6 bytes)
 *   versão, ID e contagens em inteiros little-endian de 32 bits
 *   nome UTF-8 em 64 bytes
 *   neurônios com IDs uint64, floats IEEE-754 binary32 e inteiros fixos
 *   sinapses com IDs/contador uint64, floats binary32 e inteiros fixos
 *
 * Versão 1 (somente leitura legada): cabeçalho nativo e arrays brutos de
 * Neuron/Synapse, portanto só interpretável com o ABI que os gravou.
 * Em pt-BR. */
#include "storage/neural_storage.h"

#include <float.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NEURAL_STORAGE_MAGIC "CBRAIN"
#define NEURAL_STORAGE_MAGIC_LEN 6u
#define NEURAL_STORAGE_PORTABLE_VERSION 2u
#define NEURAL_STORAGE_V2_NEURON_BYTES 44u
#define NEURAL_STORAGE_V2_SYNAPSE_BYTES 40u
/* Limite de sanidade contra arquivos corrompidos. */
#define NEURAL_STORAGE_MAX_ITEMS 1000000u

static int write_u32_le(FILE *f, uint32_t value)
{
    unsigned char bytes[4];

    bytes[0] = (unsigned char)(value & UINT32_C(0xff));
    bytes[1] = (unsigned char)((value >> 8) & UINT32_C(0xff));
    bytes[2] = (unsigned char)((value >> 16) & UINT32_C(0xff));
    bytes[3] = (unsigned char)((value >> 24) & UINT32_C(0xff));
    return fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
}

static int read_u32_le(FILE *f, uint32_t *out)
{
    unsigned char bytes[4];

    if (out == NULL || fread(bytes, 1, sizeof bytes, f) != sizeof bytes) {
        return 0;
    }
    *out = (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
    return 1;
}

static int write_u64_le(FILE *f, uint64_t value)
{
    unsigned char bytes[8];
    unsigned int i;

    for (i = 0; i < 8u; i++) {
        bytes[i] = (unsigned char)(value & UINT64_C(0xff));
        value >>= 8;
    }
    return fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
}

static int read_u64_le(FILE *f, uint64_t *out)
{
    unsigned char bytes[8];
    uint64_t value = 0;
    unsigned int i;

    if (out == NULL || fread(bytes, 1, sizeof bytes, f) != sizeof bytes) {
        return 0;
    }
    for (i = 0; i < 8u; i++) {
        value |= (uint64_t)bytes[i] << (8u * i);
    }
    *out = value;
    return 1;
}

static int float32_wire_supported(void)
{
#if FLT_RADIX != 2 || FLT_MANT_DIG != 24 || FLT_MAX_EXP != 128 || \
    FLT_MIN_EXP != -125
    return 0;
#else
    float one = 1.0f;
    uint32_t bits = 0;

    if (sizeof one != sizeof bits) {
        return 0;
    }
    memcpy(&bits, &one, sizeof bits);
    return bits == UINT32_C(0x3f800000);
#endif
}

static int write_f32_le(FILE *f, float value)
{
    uint32_t bits = 0;

    if (!float32_wire_supported() || sizeof value != sizeof bits) {
        return 0;
    }
    memcpy(&bits, &value, sizeof bits);
    return write_u32_le(f, bits);
}

static int read_f32_le(FILE *f, float *out)
{
    uint32_t bits = 0;

    if (out == NULL || !float32_wire_supported() ||
        !read_u32_le(f, &bits) || sizeof *out != sizeof bits) {
        return 0;
    }
    memcpy(out, &bits, sizeof bits);
    return 1;
}

static int unsigned_int_to_u32(unsigned int value, uint32_t *out)
{
    if (out == NULL) {
        return 0;
    }
#if UINT_MAX > UINT32_MAX
    if (value > UINT32_MAX) {
        return 0;
    }
#endif
    *out = (uint32_t)value;
    return 1;
}

static int u32_to_unsigned_int(uint32_t value, unsigned int *out)
{
    if (out == NULL) {
        return 0;
    }
#if UINT_MAX < UINT32_MAX
    if (value > UINT_MAX) {
        return 0;
    }
#endif
    *out = (unsigned int)value;
    return 1;
}

static int ulong_to_u64(unsigned long value, uint64_t *out)
{
    if (out == NULL) {
        return 0;
    }
#if ULONG_MAX > UINT64_MAX
    if (value > UINT64_MAX) {
        return 0;
    }
#endif
    *out = (uint64_t)value;
    return 1;
}

static int u64_to_ulong(uint64_t value, unsigned long *out)
{
    if (out == NULL) {
        return 0;
    }
#if ULONG_MAX < UINT64_MAX
    if (value > ULONG_MAX) {
        return 0;
    }
#endif
#ifdef NEURAL_STORAGE_TEST_ULONG_MAX
    if (value > (uint64_t)NEURAL_STORAGE_TEST_ULONG_MAX) {
        return 0;
    }
#endif
    *out = (unsigned long)value;
    return 1;
}

static int is_ulong_terminal_id(unsigned long value)
{
#ifdef NEURAL_STORAGE_TEST_ULONG_MAX
    return value == (unsigned long)NEURAL_STORAGE_TEST_ULONG_MAX;
#else
    return value == ULONG_MAX;
#endif
}

/* A versão 2 representa campos int como complemento de dois de 32 bits,
 * sem copiar a representação nativa do int para o arquivo. */
static int int_to_i32_bits(int value, uint32_t *out)
{
    int64_t wide = (int64_t)value;

    if (out == NULL || wide < INT32_MIN || wide > INT32_MAX) {
        return 0;
    }
    if (wide >= 0) {
        *out = (uint32_t)wide;
    } else {
        *out = (uint32_t)(UINT64_C(0x100000000) - (uint64_t)(-wide));
    }
    return 1;
}

static int bits_to_int(uint32_t bits, int *out)
{
    int64_t wide;

    if (out == NULL) {
        return 0;
    }
    if (bits <= (uint32_t)INT32_MAX) {
        wide = (int64_t)bits;
    } else {
        wide = (int64_t)bits - INT64_C(0x100000000);
    }
    if (wide < (int64_t)INT_MIN || wide > (int64_t)INT_MAX) {
        return 0;
    }
    *out = (int)wide;
    return 1;
}

static int write_i32_le(FILE *f, int value)
{
    uint32_t bits = 0;

    return int_to_i32_bits(value, &bits) && write_u32_le(f, bits);
}

static int read_i32_le(FILE *f, int *out)
{
    uint32_t bits = 0;

    return read_u32_le(f, &bits) && bits_to_int(bits, out);
}

/* Os mesmos decodificadores servem à pré-validação sem destino e à leitura
 * final no vetor, para não manter duas cópias da lógica de conversão. */
static int read_v2_neuron_record(FILE *f, Neuron *out)
{
    Neuron temporary;
    Neuron *neuron = out == NULL ? &temporary : out;
    uint64_t id64 = 0;
    uint32_t age = 0;
    uint32_t region_id = 0;

    return read_u64_le(f, &id64) && u64_to_ulong(id64, &neuron->id) &&
           read_f32_le(f, &neuron->activation) &&
           read_f32_le(f, &neuron->potential) &&
           read_f32_le(f, &neuron->energy) &&
           read_f32_le(f, &neuron->importance) &&
           read_u32_le(f, &age) && u32_to_unsigned_int(age, &neuron->age) &&
           read_u32_le(f, &region_id) &&
           u32_to_unsigned_int(region_id, &neuron->region_id) &&
           read_i32_le(f, &neuron->alive) &&
           read_f32_le(f, &neuron->plasticity) &&
           read_i32_le(f, &neuron->specialization);
}

static int read_v2_synapse_record(FILE *f, Synapse *out)
{
    Synapse temporary;
    Synapse *synapse = out == NULL ? &temporary : out;
    uint64_t source = 0;
    uint64_t target = 0;
    uint64_t activations = 0;

    return read_u64_le(f, &source) &&
           u64_to_ulong(source, &synapse->source_id) &&
           read_u64_le(f, &target) &&
           u64_to_ulong(target, &synapse->target_id) &&
           read_f32_le(f, &synapse->weight) &&
           read_f32_le(f, &synapse->strength) &&
           read_f32_le(f, &synapse->learning_rate) &&
           read_u64_le(f, &activations) &&
           u64_to_ulong(activations, &synapse->activations) &&
           read_i32_le(f, &synapse->active);
}

static int validate_v2_records(FILE *f, unsigned int neurons,
                               unsigned int synapses)
{
    unsigned long maximum_id = 0;
    unsigned int i;

    for (i = 0; i < neurons; i++) {
        Neuron neuron;

        if (!read_v2_neuron_record(f, &neuron)) {
            return 0;
        }
        if (neuron.id > maximum_id) {
            maximum_id = neuron.id;
        }
    }
    if (is_ulong_terminal_id(maximum_id)) {
        return 0;
    }
    for (i = 0; i < synapses; i++) {
        if (!read_v2_synapse_record(f, NULL)) {
            return 0;
        }
    }
    return 1;
}

static int counts_allowed(uint32_t neurons, uint32_t synapses,
                          unsigned int max_neurons,
                          unsigned int max_synapses)
{
    if (neurons > NEURAL_STORAGE_MAX_ITEMS ||
        synapses > NEURAL_STORAGE_MAX_ITEMS ||
        (uintmax_t)neurons > (uintmax_t)max_neurons ||
        (uintmax_t)synapses > (uintmax_t)max_synapses) {
        return 0;
    }
#if UINT_MAX < UINT32_MAX
    return neurons <= UINT_MAX && synapses <= UINT_MAX;
#else
    return 1;
#endif
}

static int file_has_exact_remaining(FILE *f, uintmax_t expected)
{
    long current;
    long end;

    if (f == NULL || expected > (uintmax_t)LONG_MAX) {
        return 0;
    }
    current = ftell(f);
    if (current < 0 || fseek(f, 0, SEEK_END) != 0) {
        return 0;
    }
    end = ftell(f);
    if (end < current || fseek(f, current, SEEK_SET) != 0) {
        return 0;
    }
    return (uintmax_t)(end - current) == expected;
}

static int array_payload_bytes(uint32_t count, size_t item_size,
                               uintmax_t *out)
{
    uintmax_t wide_count = (uintmax_t)count;
    uintmax_t wide_item_size = (uintmax_t)item_size;

    if (out == NULL ||
        (wide_count != 0 && wide_item_size > UINTMAX_MAX / wide_count)) {
        return 0;
    }
    *out = wide_count * wide_item_size;
    return 1;
}

static NeuralNetwork *create_loaded_network(unsigned int id,
                                            const char name[64],
                                            uint32_t neurons,
                                            uint32_t synapses)
{
    unsigned int capacity = (unsigned int)neurons;
    NeuralNetwork *net;

    if (capacity < (unsigned int)synapses) {
        capacity = (unsigned int)synapses;
    }
    if (capacity < 8u) {
        capacity = 8u;
    }
#if SIZE_MAX <= UINT_MAX
    if ((size_t)capacity > SIZE_MAX / sizeof(Neuron) ||
        (size_t)capacity > SIZE_MAX / sizeof(Synapse)) {
        return NULL;
    }
#endif
    net = network_create(id, name, capacity);
    if (net != NULL) {
        net->neuron_count = (unsigned int)neurons;
        net->synapse_count = (unsigned int)synapses;
    }
    return net;
}

static int finish_loaded_network(NeuralNetwork *net)
{
    unsigned long maximum = 0;
    unsigned int i;

    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id > maximum) {
            maximum = net->neurons[i].id;
        }
    }
    if (is_ulong_terminal_id(maximum)) {
        return 0;
    }
    net->next_neuron_id = maximum + 1ul;
    return 1;
}

static NeuralNetwork *read_v1_payload(FILE *f, unsigned int max_neurons,
                                      unsigned int max_synapses)
{
    uint32_t id = 0;
    uint32_t neurons = 0;
    uint32_t synapses = 0;
    uintmax_t neuron_bytes = 0;
    uintmax_t synapse_bytes = 0;
    char name[64];
    NeuralNetwork *net = NULL;

    if (fread(&id, sizeof id, 1, f) != 1 ||
        fread(name, 1, sizeof name, f) != sizeof name ||
        fread(&neurons, sizeof neurons, 1, f) != 1 ||
        fread(&synapses, sizeof synapses, 1, f) != 1 ||
        !counts_allowed(neurons, synapses, max_neurons, max_synapses)) {
        return NULL;
    }
#if UINT_MAX < UINT32_MAX
    if (id > UINT_MAX) {
        return NULL;
    }
#endif
    if (!array_payload_bytes(neurons, sizeof(Neuron), &neuron_bytes) ||
        !array_payload_bytes(synapses, sizeof(Synapse), &synapse_bytes) ||
        neuron_bytes > UINTMAX_MAX - synapse_bytes ||
        !file_has_exact_remaining(f, neuron_bytes + synapse_bytes)) {
        return NULL;
    }
    name[sizeof name - 1u] = '\0';
    net = create_loaded_network((unsigned int)id, name, neurons, synapses);
    if (net == NULL) {
        return NULL;
    }
    if ((neurons > 0 &&
         fread(net->neurons, sizeof *net->neurons, neurons, f) != neurons) ||
        (synapses > 0 &&
         fread(net->synapses, sizeof *net->synapses, synapses, f) !=
             synapses)) {
        network_destroy(net);
        return NULL;
    }
    return net;
}

static NeuralNetwork *read_v2_payload(FILE *f, unsigned int max_neurons,
                                      unsigned int max_synapses)
{
    uint32_t id32 = 0;
    uint32_t neurons32 = 0;
    uint32_t synapses32 = 0;
    uintmax_t expected_payload = 0;
    unsigned int id = 0;
    unsigned int neurons = 0;
    unsigned int synapses = 0;
    char name[64];
    NeuralNetwork *net = NULL;
    unsigned int i;
    long payload_position;

    if (!float32_wire_supported() ||
        !read_u32_le(f, &id32) ||
        fread(name, 1, sizeof name, f) != sizeof name ||
        !read_u32_le(f, &neurons32) || !read_u32_le(f, &synapses32) ||
        !counts_allowed(neurons32, synapses32, max_neurons, max_synapses) ||
        !u32_to_unsigned_int(id32, &id) ||
        !u32_to_unsigned_int(neurons32, &neurons) ||
        !u32_to_unsigned_int(synapses32, &synapses) ||
        memchr(name, '\0', sizeof name) == NULL) {
        return NULL;
    }
    expected_payload = (uintmax_t)neurons32 *
                           NEURAL_STORAGE_V2_NEURON_BYTES +
                       (uintmax_t)synapses32 *
                           NEURAL_STORAGE_V2_SYNAPSE_BYTES;
    payload_position = ftell(f);
    if (payload_position < 0 ||
        !file_has_exact_remaining(f, expected_payload) ||
        !validate_v2_records(f, neurons, synapses) ||
        fseek(f, payload_position, SEEK_SET) != 0) {
        return NULL;
    }
    name[sizeof name - 1u] = '\0';
    net = create_loaded_network(id, name, neurons32, synapses32);
    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < neurons; i++) {
        if (!read_v2_neuron_record(f, &net->neurons[i])) {
            network_destroy(net);
            return NULL;
        }
    }
    for (i = 0; i < synapses; i++) {
        if (!read_v2_synapse_record(f, &net->synapses[i])) {
            network_destroy(net);
            return NULL;
        }
    }
    return net;
}

/* Salva sempre no formato canônico v2; nunca grava padding ou tipos nativos. */
int neural_storage_save(const NeuralNetwork *net, const char *path)
{
    FILE *f = NULL;
    uint32_t id = 0;
    uint32_t neurons = 0;
    uint32_t synapses = 0;
    char name[64];
    unsigned int i;
    int ok = 0;

    if (net == NULL || path == NULL || !float32_wire_supported() ||
        (net->neuron_count > 0 && net->neurons == NULL) ||
        (net->synapse_count > 0 && net->synapses == NULL) ||
        net->neuron_count > NEURAL_STORAGE_MAX_ITEMS ||
        net->synapse_count > NEURAL_STORAGE_MAX_ITEMS ||
        !unsigned_int_to_u32(net->id, &id) ||
        !unsigned_int_to_u32(net->neuron_count, &neurons) ||
        !unsigned_int_to_u32(net->synapse_count, &synapses)) {
        return 0;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    memset(name, 0, sizeof name);
    memcpy(name, net->name, sizeof name - 1u);

    ok = fwrite(NEURAL_STORAGE_MAGIC, 1, NEURAL_STORAGE_MAGIC_LEN, f) ==
             NEURAL_STORAGE_MAGIC_LEN &&
         write_u32_le(f, NEURAL_STORAGE_PORTABLE_VERSION) &&
         write_u32_le(f, id) &&
         fwrite(name, 1, sizeof name, f) == sizeof name &&
         write_u32_le(f, neurons) && write_u32_le(f, synapses);
    for (i = 0; ok && i < net->neuron_count; i++) {
        const Neuron *n = &net->neurons[i];
        uint64_t neuron_id = 0;
        uint32_t age = 0;
        uint32_t region_id = 0;

        ok = ulong_to_u64(n->id, &neuron_id) &&
             unsigned_int_to_u32(n->age, &age) &&
             unsigned_int_to_u32(n->region_id, &region_id) &&
             write_u64_le(f, neuron_id) &&
             write_f32_le(f, n->activation) &&
             write_f32_le(f, n->potential) &&
             write_f32_le(f, n->energy) &&
             write_f32_le(f, n->importance) &&
             write_u32_le(f, age) && write_u32_le(f, region_id) &&
             write_i32_le(f, n->alive) &&
             write_f32_le(f, n->plasticity) &&
             write_i32_le(f, n->specialization);
    }
    for (i = 0; ok && i < net->synapse_count; i++) {
        const Synapse *s = &net->synapses[i];
        uint64_t source = 0;
        uint64_t target = 0;
        uint64_t activations = 0;

        ok = ulong_to_u64(s->source_id, &source) &&
             ulong_to_u64(s->target_id, &target) &&
             ulong_to_u64(s->activations, &activations) &&
             write_u64_le(f, source) && write_u64_le(f, target) &&
             write_f32_le(f, s->weight) &&
             write_f32_le(f, s->strength) &&
             write_f32_le(f, s->learning_rate) &&
             write_u64_le(f, activations) && write_i32_le(f, s->active);
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

/* Carrega v1 no ABI nativo ou v2 no formato canônico portable. */
NeuralNetwork *neural_storage_load_limited(const char *path,
                                           unsigned int max_neurons,
                                           unsigned int max_synapses)
{
    FILE *f = NULL;
    char magic[NEURAL_STORAGE_MAGIC_LEN];
    unsigned char version_bytes[4];
    uint32_t version_le = 0;
    uint32_t version_native = 0;
    NeuralNetwork *net = NULL;
    int close_ok = 0;

    if (path == NULL) {
        return NULL;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    if (fread(magic, 1, sizeof magic, f) != sizeof magic ||
        memcmp(magic, NEURAL_STORAGE_MAGIC, sizeof magic) != 0 ||
        fread(version_bytes, 1, sizeof version_bytes, f) !=
            sizeof version_bytes) {
        fclose(f);
        return NULL;
    }
    version_le = (uint32_t)version_bytes[0] |
                 ((uint32_t)version_bytes[1] << 8) |
                 ((uint32_t)version_bytes[2] << 16) |
                 ((uint32_t)version_bytes[3] << 24);
    memcpy(&version_native, version_bytes, sizeof version_native);
    if (version_native == NEURAL_STORAGE_LEGACY_VERSION) {
        net = read_v1_payload(f, max_neurons, max_synapses);
    } else if (version_le == NEURAL_STORAGE_PORTABLE_VERSION) {
        net = read_v2_payload(f, max_neurons, max_synapses);
    }
    if (net == NULL) {
        fclose(f);
        return NULL;
    }
    if (fgetc(f) != EOF || ferror(f)) {
        fclose(f);
        network_destroy(net);
        return NULL;
    }
    close_ok = fclose(f) == 0;
    if (!close_ok || !finish_loaded_network(net)) {
        network_destroy(net);
        return NULL;
    }
    return net;
}

NeuralNetwork *neural_storage_load(const char *path)
{
    return neural_storage_load_limited(path, NEURAL_STORAGE_MAX_ITEMS,
                                       NEURAL_STORAGE_MAX_ITEMS);
}
