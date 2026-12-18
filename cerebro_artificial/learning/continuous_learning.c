/* continuous_learning.c - Aprendizado continuo condicionado ao conteudo.
 * Cada token lexical canonico recebe um neuronio proprio; somente as
 * conexoes direcionadas entre tokens adjacentes da experiencia recebem
 * feedback. A fila e a rede usam locks separados, sem inverter sua ordem. */
#define _POSIX_C_SOURCE 200809L

#include "learning/continuous_learning.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "language/utf8_util.h"
#include "learning/plasticity.h"

/* Intervalo de espera da thread quando a fila esta vazia: 10 ms. */
#define LEARNING_ESPERA_VAZIA_NS 10000000L
/* Pausa curta apos processar um lote, para nao monopolizar a CPU. */
#define LEARNING_ESPERA_LOTE_NS 1000000L
#define LEARNING_DEFAULT_MAX_NEURONS 10000u
#define LEARNING_DEFAULT_MAX_SYNAPSES 100000u
#define LEARNING_DEFAULT_MAX_RAM_BYTES (512u * 1024u * 1024u)

typedef struct {
    char tokens[LEARNING_CONTENT_MAX_TOKENS]
         [LEARNING_TOKEN_MAX_BYTES + 1u];
    unsigned long neuron_ids[LEARNING_CONTENT_MAX_TOKENS];
    unsigned int count;
} ParsedContent;

/* Letras aceitas pelo lexico atual (ASCII e Latin-1). */
static int lexical_letter(unsigned int cp)
{
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
        return 1;
    }
    return cp >= 0x00C0 && cp <= 0x00FF && cp != 0x00D7 && cp != 0x00F7;
}

static unsigned int lexical_lower(unsigned int cp)
{
    if (cp >= 'A' && cp <= 'Z') {
        return cp + ('a' - 'A');
    }
    switch (cp) {
    case 0x00C1: return 0x00E1;
    case 0x00C0: return 0x00E0;
    case 0x00C2: return 0x00E2;
    case 0x00C3: return 0x00E3;
    case 0x00C9: return 0x00E9;
    case 0x00CA: return 0x00EA;
    case 0x00CD: return 0x00ED;
    case 0x00D3: return 0x00F3;
    case 0x00D4: return 0x00F4;
    case 0x00D5: return 0x00F5;
    case 0x00DA: return 0x00FA;
    case 0x00DC: return 0x00FC;
    case 0x00C7: return 0x00E7;
    default: return cp;
    }
}

static int utf8_encode(unsigned int cp, char out[4])
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    if (cp <= 0x10FFFF) {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        return 4;
    }
    return 0;
}

/* Diferencia UTF-8 invalido de um caractere Latin-1 isolado: o helper
 * compartilhado consome um byte para recuperar; aqui entrada invalida e
 * recusada para que ela nunca seja normalizada para outro token. */
static int decode_strict(const char *text, size_t offset,
                         unsigned int *cp, int *consumed)
{
    const unsigned char first = (unsigned char)text[offset];
    int expected = 0;
    int decoded = 0;

    if (first < 0x80) {
        expected = 1;
    } else if (first >= 0xC2 && first <= 0xDF) {
        expected = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
        expected = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
        expected = 4;
    } else {
        return 0;
    }
    decoded = utf8_decode_cp(text + offset, cp);
    if (decoded != expected) {
        return 0;
    }
    *consumed = decoded;
    return 1;
}

static int fechar_token(ParsedContent *parsed, char *word, size_t length)
{
    if (length == 0) {
        return 1;
    }
    if (parsed->count >= LEARNING_CONTENT_MAX_TOKENS) {
        return 0;
    }
    word[length] = '\0';
    memcpy(parsed->tokens[parsed->count], word, length + 1u);
    parsed->count++;
    return 1;
}

/* Tokenizador sem truncamento: usa as mesmas letras e a mesma conversao
 * para minusculas do lexico; UTF-8 invalido ou token acima de 127 bytes
 * invalida a experiencia inteira antes de qualquer alteracao da rede. */
static int parse_content(const char *text, ParsedContent *parsed)
{
    char word[LEARNING_TOKEN_MAX_BYTES + 1u];
    size_t used = 0;
    size_t offset = 0;

    if (text == NULL || parsed == NULL) {
        return 0;
    }
    memset(parsed, 0, sizeof *parsed);
    while (text[offset] != '\0') {
        unsigned int cp = 0;
        int consumed = 0;

        if (!decode_strict(text, offset, &cp, &consumed)) {
            return 0;
        }
        offset += (size_t)consumed;
        if (lexical_letter(cp)) {
            char bytes[4];
            int length = utf8_encode(lexical_lower(cp), bytes);

            if (length <= 0 || used + (size_t)length > LEARNING_TOKEN_MAX_BYTES) {
                return 0;
            }
            memcpy(word + used, bytes, (size_t)length);
            used += (size_t)length;
        } else if (!fechar_token(parsed, word, used)) {
            return 0;
        } else {
            used = 0;
        }
    }
    if (!fechar_token(parsed, word, used)) {
        return 0;
    }
    return parsed->count > 0;
}

static int token_is_canonical(const char *token)
{
    ParsedContent parsed;

    return token != NULL && parse_content(token, &parsed) &&
           parsed.count == 1 && strcmp(parsed.tokens[0], token) == 0;
}

static int binding_find(const TokenBinding *bindings, unsigned int count,
                        const char *token)
{
    unsigned int i;

    for (i = 0; i < count; i++) {
        if (strcmp(bindings[i].token, token) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static Neuron *find_neuron_any(NeuralNetwork *net, unsigned long id)
{
    unsigned int i;

    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id == id) {
            return &net->neurons[i];
        }
    }
    return NULL;
}

static unsigned long max_neuron_id(const NeuralNetwork *net);

static int ensure_capacity(unsigned int current, unsigned int needed,
                           unsigned int hard_max, unsigned int *capacity)
{
    unsigned int next;

    if (capacity == NULL || needed > hard_max) {
        return 0;
    }
    if (current >= needed) {
        *capacity = current;
        return 1;
    }
    next = current == 0 ? 8u : current;
    while (next < needed) {
        if (next > hard_max / 2u) {
            next = hard_max;
        } else {
            next *= 2u;
        }
    }
    *capacity = next;
    return 1;
}

static int reserve_network(NeuralNetwork *net, unsigned int neurons_needed,
                           unsigned int synapses_needed)
{
    unsigned int neuron_capacity = 0;
    unsigned int synapse_capacity = 0;
    Neuron *neurons = NULL;
    Synapse *synapses = NULL;

    if (!ensure_capacity(net->neuron_capacity, neurons_needed,
                         LEARNING_DEFAULT_MAX_NEURONS, &neuron_capacity) ||
        !ensure_capacity(net->synapse_capacity, synapses_needed,
                         LEARNING_DEFAULT_MAX_SYNAPSES, &synapse_capacity)) {
        return 0;
    }
#if SIZE_MAX <= UINT_MAX
    if ((size_t)neuron_capacity > SIZE_MAX / sizeof *neurons ||
        (size_t)synapse_capacity > SIZE_MAX / sizeof *synapses) {
        return 0;
    }
#endif
    if (neuron_capacity != net->neuron_capacity) {
        neurons = realloc(net->neurons,
                          (size_t)neuron_capacity * sizeof *neurons);
        if (neurons == NULL) {
            return 0;
        }
        net->neurons = neurons;
        net->neuron_capacity = neuron_capacity;
    }
    if (synapse_capacity != net->synapse_capacity) {
        synapses = realloc(net->synapses,
                           (size_t)synapse_capacity * sizeof *synapses);
        if (synapses == NULL) {
            return 0;
        }
        net->synapses = synapses;
        net->synapse_capacity = synapse_capacity;
    }
    return 1;
}

static int reserve_bindings(LearningEngine *le, unsigned int needed)
{
    unsigned int capacity = 0;
    TokenBinding *bindings = NULL;

    if (!ensure_capacity(le->binding_capacity, needed,
                         LEARNING_DEFAULT_MAX_NEURONS, &capacity)) {
        return 0;
    }
#if SIZE_MAX <= UINT_MAX
    if ((size_t)capacity > SIZE_MAX / sizeof *bindings) {
        return 0;
    }
#endif
    if (capacity == le->binding_capacity) {
        return 1;
    }
    bindings = realloc(le->bindings, (size_t)capacity * sizeof *bindings);
    if (bindings == NULL) {
        return 0;
    }
    le->bindings = bindings;
    le->binding_capacity = capacity;
    return 1;
}

static int default_growth_allowed(const NeuralNetwork *net,
                                  unsigned int new_neurons,
                                  unsigned int new_synapses,
                                  unsigned int new_bindings,
                                  unsigned int current_bindings)
{
    size_t bytes = 0;
    size_t neurons;
    size_t synapses;
    size_t bindings;

    if (new_neurons > UINT_MAX - net->neuron_count ||
        new_synapses > UINT_MAX - net->synapse_count ||
        new_bindings > UINT_MAX - current_bindings) {
        return 0;
    }
    neurons = (size_t)net->neuron_count + new_neurons;
    synapses = (size_t)net->synapse_count + new_synapses;
    bindings = (size_t)current_bindings + new_bindings;
    if (neurons > LEARNING_DEFAULT_MAX_NEURONS ||
        synapses > LEARNING_DEFAULT_MAX_SYNAPSES ||
        bindings > LEARNING_DEFAULT_MAX_NEURONS) {
        return 0;
    }
#if SIZE_MAX <= UINT_MAX
    if (neurons > SIZE_MAX / sizeof(Neuron) ||
        synapses > SIZE_MAX / sizeof(Synapse) ||
        bindings > SIZE_MAX / sizeof(TokenBinding)) {
        return 0;
    }
#endif
    bytes = neurons * sizeof(Neuron) + synapses * sizeof(Synapse) +
            bindings * sizeof(TokenBinding);
    return bytes < LEARNING_DEFAULT_MAX_RAM_BYTES;
}

/* Constrói a representacao do texto e aplica feedback somente as arestas
 * direcionadas entre tokens adjacentes, sem decaimento de outras sinapses. */
static int apply_content_experience(LearningEngine *le, const Experience *item)
{
    ParsedContent parsed;
    TokenBinding planned[LEARNING_CONTENT_MAX_TOKENS];
    ContentConnection connections[LEARNING_CONTENT_MAX_TOKENS - 1u];
    unsigned int planned_count = 0;
    unsigned int connection_count = 0;
    unsigned int new_synapses = 0;
    unsigned int old_neurons = 0;
    unsigned int old_synapses = 0;
    unsigned int old_bindings = 0;
    unsigned long old_next_neuron_id = 0;
    unsigned long next_new_neuron_id = 0;
    unsigned int neuron_capacity = 0;
    unsigned int synapse_capacity = 0;
    float *saved_activation = NULL;
    LearningGrowthGuard guard = NULL;
    void *guard_context = NULL;
    unsigned int i;
    int ok = 0;

    if (le == NULL || le->net == NULL || item == NULL ||
        !learning_bindings_validate(le->net, le->bindings,
                                    le->binding_count) ||
        !parse_content(item->text, &parsed)) {
        return 0;
    }
    next_new_neuron_id = le->net->next_neuron_id;
    {
        unsigned long maximum = max_neuron_id(le->net);

        if (next_new_neuron_id <= maximum) {
            next_new_neuron_id = maximum == ULONG_MAX ? 0 : maximum + 1ul;
        }
    }

    for (i = 0; i < parsed.count; i++) {
        int index = binding_find(le->bindings, le->binding_count,
                                 parsed.tokens[i]);
        unsigned int j;

        if (index >= 0) {
            TokenBinding *binding = &le->bindings[index];
            Neuron *neuron = find_neuron_any(le->net, binding->neuron_id);

            if (neuron == NULL || !neuron->alive ||
                neuron->specialization != SPEC_LEXICAL) {
                return 0;
            }
            parsed.neuron_ids[i] = binding->neuron_id;
            continue;
        }
        for (j = 0; j < planned_count; j++) {
            if (strcmp(planned[j].token, parsed.tokens[i]) == 0) {
                break;
            }
        }
        if (j == planned_count) {
            unsigned long id;

            if (planned_count >= LEARNING_CONTENT_MAX_TOKENS ||
                next_new_neuron_id == 0 ||
                next_new_neuron_id == ULONG_MAX) {
                return 0;
            }
            id = next_new_neuron_id++;
            snprintf(planned[planned_count].token,
                     sizeof planned[planned_count].token, "%s",
                     parsed.tokens[i]);
            planned[planned_count].neuron_id = id;
            planned_count++;
        }
        parsed.neuron_ids[i] = planned[j].neuron_id;
    }

    for (i = 0; i + 1u < parsed.count; i++) {
        ContentConnection pair;
        unsigned int j;
        int duplicate = 0;

        pair.source_id = parsed.neuron_ids[i];
        pair.target_id = parsed.neuron_ids[i + 1u];
        for (j = 0; j < connection_count; j++) {
            if (connections[j].source_id == pair.source_id &&
                connections[j].target_id == pair.target_id) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        connections[connection_count++] = pair;
        if (network_find_synapse(le->net, pair.source_id,
                                 pair.target_id) == NULL) {
            new_synapses++;
        }
    }

    pthread_mutex_lock(&le->lock);
    guard = le->growth_guard;
    guard_context = le->growth_guard_context;
    pthread_mutex_unlock(&le->lock);
    if (guard != NULL) {
        if (!guard(guard_context, planned_count, new_synapses,
                   planned_count)) {
            return 0;
        }
    } else if (!default_growth_allowed(le->net, planned_count,
                                       new_synapses, planned_count,
                                       le->binding_count)) {
        return 0;
    }

    old_neurons = le->net->neuron_count;
    old_synapses = le->net->synapse_count;
    old_bindings = le->binding_count;
    old_next_neuron_id = le->net->next_neuron_id;
#if SIZE_MAX <= UINT_MAX
    if ((size_t)old_neurons > SIZE_MAX / sizeof *saved_activation) {
        return 0;
    }
#endif
    if (old_neurons > 0) {
        saved_activation = malloc((size_t)old_neurons *
                                  sizeof *saved_activation);
        if (saved_activation == NULL) {
            return 0;
        }
        for (i = 0; i < old_neurons; i++) {
            saved_activation[i] = le->net->neurons[i].activation;
        }
    }
    if (planned_count > UINT_MAX - old_neurons ||
        new_synapses > UINT_MAX - old_synapses ||
        planned_count > UINT_MAX - old_bindings ||
        !ensure_capacity(le->net->neuron_capacity,
                         old_neurons + planned_count,
                         LEARNING_DEFAULT_MAX_NEURONS, &neuron_capacity) ||
        !ensure_capacity(le->net->synapse_capacity,
                         old_synapses + new_synapses,
                         LEARNING_DEFAULT_MAX_SYNAPSES, &synapse_capacity) ||
        !reserve_bindings(le, old_bindings + planned_count) ||
        !reserve_network(le->net, old_neurons + planned_count,
                         old_synapses + new_synapses)) {
        free(saved_activation);
        return 0;
    }

    for (i = 0; i < planned_count; i++) {
        unsigned long id;

        le->net->next_neuron_id = planned[i].neuron_id;
        id = network_add_neuron(le->net, SPEC_LEXICAL);

        if (id != planned[i].neuron_id) {
            goto rollback;
        }
        le->bindings[le->binding_count] = planned[i];
        le->binding_count++;
    }
    for (i = 0; i < connection_count; i++) {
        if (network_find_synapse(le->net, connections[i].source_id,
                                 connections[i].target_id) == NULL &&
            !network_add_synapse(le->net, connections[i].source_id,
                                 connections[i].target_id, 0.5f)) {
            goto rollback;
        }
    }

    for (i = 0; i < le->net->neuron_count; i++) {
        le->net->neurons[i].activation = 0.0f;
    }
    for (i = 0; i < parsed.count; i++) {
        Neuron *neuron = find_neuron_any(le->net, parsed.neuron_ids[i]);

        if (neuron == NULL || !neuron->alive) {
            goto rollback;
        }
        neuron->activation = 1.0f;
    }
    (void)plasticity_apply_associated(le->net, connections,
                                      connection_count,
                                      0.05f * item->reward);
    for (i = 0; i < old_neurons; i++) {
        le->net->neurons[i].activation = saved_activation[i];
    }
    ok = 1;
    goto done;

rollback:
    le->net->neuron_count = old_neurons;
    le->net->synapse_count = old_synapses;
    le->net->next_neuron_id = old_next_neuron_id;
    le->binding_count = old_bindings;
    for (i = 0; i < old_neurons; i++) {
        le->net->neurons[i].activation = saved_activation[i];
    }
done:
    free(saved_activation);
    return ok;
}

static int compare_ulong(const void *left, const void *right)
{
    unsigned long a = *(const unsigned long *)left;
    unsigned long b = *(const unsigned long *)right;

    return a < b ? -1 : a > b ? 1 : 0;
}

typedef struct {
    unsigned long id;
    int alive;
    int lexical;
} NeuronKey;

static int compare_neuron_key(const void *left, const void *right)
{
    const NeuronKey *a = (const NeuronKey *)left;
    const NeuronKey *b = (const NeuronKey *)right;

    return a->id < b->id ? -1 : a->id > b->id ? 1 : 0;
}

static int compare_binding_token(const void *left, const void *right)
{
    const TokenBinding *a = *(const TokenBinding *const *)left;
    const TokenBinding *b = *(const TokenBinding *const *)right;

    return strcmp(a->token, b->token);
}

typedef struct {
    unsigned long source;
    unsigned long target;
} SynapseKey;

static int compare_synapse_key(const void *left, const void *right)
{
    const SynapseKey *a = (const SynapseKey *)left;
    const SynapseKey *b = (const SynapseKey *)right;

    if (a->source != b->source) {
        return a->source < b->source ? -1 : 1;
    }
    return a->target < b->target ? -1 : a->target > b->target ? 1 : 0;
}

static const NeuronKey *find_neuron_key(const NeuronKey *neurons,
                                        unsigned int count,
                                        unsigned long id)
{
    unsigned int low = 0;
    unsigned int high = count;

    while (low < high) {
        unsigned int middle = low + (high - low) / 2u;

        if (neurons[middle].id == id) {
            return &neurons[middle];
        }
        if (neurons[middle].id < id) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return NULL;
}

/* Confirma que o arquivo de vínculos não omite tokens, não duplica IDs e
 * não aponta para neurônios genéricos, mortos ou com conexões ambíguas. */
int learning_bindings_validate(const NeuralNetwork *net,
                               const TokenBinding *bindings,
                               unsigned int binding_count)
{
    NeuronKey *neurons = NULL;
    SynapseKey *keys = NULL;
    const TokenBinding **tokens = NULL;
    unsigned long *binding_ids = NULL;
    unsigned int lexical_count = 0;
    unsigned int i;
    int valid = 0;

    if (net == NULL || (binding_count > 0 && bindings == NULL) ||
        (net->neuron_count > 0 && net->neurons == NULL) ||
        (net->synapse_count > 0 && net->synapses == NULL) ||
        net->next_neuron_id == 0 ||
        net->neuron_count > LEARNING_DEFAULT_MAX_NEURONS ||
        net->synapse_count > LEARNING_DEFAULT_MAX_SYNAPSES ||
        binding_count > net->neuron_count) {
        return 0;
    }
    if (net->neuron_count > 0) {
        neurons = malloc((size_t)net->neuron_count * sizeof *neurons);
        if (neurons == NULL) {
            return 0;
        }
    }
    if (net->synapse_count > 0) {
        keys = malloc((size_t)net->synapse_count * sizeof *keys);
        if (keys == NULL) {
            free(neurons);
            return 0;
        }
    }
    if (binding_count > 0) {
        tokens = malloc((size_t)binding_count * sizeof *tokens);
        binding_ids = malloc((size_t)binding_count * sizeof *binding_ids);
        if (tokens == NULL || binding_ids == NULL) {
            free(binding_ids);
            free(tokens);
            free(keys);
            free(neurons);
            return 0;
        }
    }
    for (i = 0; i < net->neuron_count; i++) {
        const Neuron *neuron = &net->neurons[i];

        if (neuron->id == 0 || (neuron->alive != 0 && neuron->alive != 1)) {
            goto done;
        }
        neurons[i].id = neuron->id;
        neurons[i].alive = neuron->alive;
        neurons[i].lexical = neuron->specialization == SPEC_LEXICAL;
        if (neuron->specialization == SPEC_LEXICAL) {
            lexical_count++;
        }
    }
    if (net->neuron_count > 1) {
        qsort(neurons, net->neuron_count, sizeof *neurons,
              compare_neuron_key);
    }
    for (i = 1; i < net->neuron_count; i++) {
        if (neurons[i - 1].id == neurons[i].id) {
            goto done;
        }
    }
    if (lexical_count != binding_count) {
        goto done;
    }
    for (i = 0; i < binding_count; i++) {
        const NeuronKey *neuron;

        if (!token_is_canonical(bindings[i].token) ||
            bindings[i].neuron_id == 0) {
            goto done;
        }
        tokens[i] = &bindings[i];
        binding_ids[i] = bindings[i].neuron_id;
        neuron = find_neuron_key(neurons, net->neuron_count,
                                 bindings[i].neuron_id);
        if (neuron == NULL || !neuron->alive || !neuron->lexical) {
            goto done;
        }
    }
    if (binding_count > 1) {
        qsort(tokens, binding_count, sizeof *tokens, compare_binding_token);
        qsort(binding_ids, binding_count, sizeof *binding_ids, compare_ulong);
    }
    for (i = 1; i < binding_count; i++) {
        if (strcmp(tokens[i - 1]->token, tokens[i]->token) == 0 ||
            binding_ids[i - 1] == binding_ids[i]) {
            goto done;
        }
    }
    for (i = 0; i < net->synapse_count; i++) {
        const NeuronKey *source;
        const NeuronKey *target;

        if (net->synapses[i].active != 0 && net->synapses[i].active != 1) {
            goto done;
        }
        source = find_neuron_key(neurons, net->neuron_count,
                                 net->synapses[i].source_id);
        target = find_neuron_key(neurons, net->neuron_count,
                                 net->synapses[i].target_id);
        if (source == NULL || target == NULL ||
            source->lexical != target->lexical) {
            goto done;
        }
        keys[i].source = net->synapses[i].source_id;
        keys[i].target = net->synapses[i].target_id;
    }
    qsort(keys, net->synapse_count, sizeof *keys, compare_synapse_key);
    for (i = 1; i < net->synapse_count; i++) {
        if (keys[i - 1].source == keys[i].source &&
            keys[i - 1].target == keys[i].target) {
            goto done;
        }
    }
    valid = 1;

done:
    free(binding_ids);
    free(tokens);
    free(keys);
    free(neurons);
    return valid;
}

/* Troca mapa/rede e descarta experiências ainda na fila. Lotes já
 * destacados carregam a geração anterior e serão ignorados ao obter lock. */
int learning_engine_replace_content_state(LearningEngine *le,
                                          NeuralNetwork *net,
                                          TokenBinding *bindings,
                                          unsigned int binding_count)
{
    TokenBinding *old_bindings = NULL;

    if (le == NULL || net == NULL ||
        !learning_bindings_validate(net, bindings, binding_count)) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    old_bindings = le->bindings;
    le->net = net;
    le->bindings = bindings;
    le->binding_count = binding_count;
    le->binding_capacity = binding_count;
    if (le->pending != NULL) {
        le->pending->count = 0;
    }
    le->generation++;
    if (le->generation == 0) {
        le->generation++;
    }
    pthread_mutex_unlock(&le->lock);
    free(old_bindings);
    return 1;
}

void learning_engine_set_growth_guard(LearningEngine *le,
                                      LearningGrowthGuard guard,
                                      void *context)
{
    if (le == NULL) {
        return;
    }
    pthread_mutex_lock(&le->lock);
    le->growth_guard = guard;
    le->growth_guard_context = context;
    pthread_mutex_unlock(&le->lock);
}

LearningEngine *learning_engine_create_with_lock(NeuralNetwork *net,
                                                  pthread_mutex_t *model_lock)
{
    LearningEngine *le;

    if (net == NULL) {
        return NULL;
    }
    le = calloc(1, sizeof *le);
    if (le == NULL) {
        return NULL;
    }
    le->net = net;
    le->model_lock = model_lock;
    le->pending = experience_log_create();
    if (le->pending == NULL) {
        free(le);
        return NULL;
    }
    if (pthread_mutex_init(&le->lock, NULL) != 0) {
        experience_log_destroy(le->pending);
        free(le);
        return NULL;
    }
    if (pthread_mutex_init(&le->lifecycle_lock, NULL) != 0) {
        pthread_mutex_destroy(&le->lock);
        experience_log_destroy(le->pending);
        free(le);
        return NULL;
    }
    if (pthread_mutex_init(&le->submission_lock, NULL) != 0) {
        pthread_mutex_destroy(&le->lifecycle_lock);
        pthread_mutex_destroy(&le->lock);
        experience_log_destroy(le->pending);
        free(le);
        return NULL;
    }
    le->running = 0;
    le->thread_started = 0;
    le->learned_count = 0;
    le->rejected_count = 0;
    le->generation = 1;
    return le;
}

LearningEngine *learning_engine_create(NeuralNetwork *net)
{
    return learning_engine_create_with_lock(net, NULL);
}

/* Aplica um lote destacado da fila. Nunca segura o mutex da fila enquanto
 * espera pelo mutex do modelo: brain_learn_text() usa a ordem inversa. */
static unsigned int aplicar_lote(LearningEngine *le, Experience *items,
                                 unsigned int count,
                                 unsigned long batch_generation)
{
    unsigned int i;
    unsigned int applied = 0;
    unsigned int rejected = 0;
    int generation_matches = 0;

    if (le == NULL || items == NULL || count == 0) {
        return 0;
    }
    if (le->model_lock != NULL) {
        pthread_mutex_lock(le->model_lock);
    }
    pthread_mutex_lock(&le->lock);
    generation_matches = le->generation == batch_generation;
    pthread_mutex_unlock(&le->lock);
    if (!generation_matches) {
        if (le->model_lock != NULL) {
            pthread_mutex_unlock(le->model_lock);
        }
        return 0;
    }
    for (i = 0; i < count; i++) {
        /* Hipóteses, previsões e recompensa zero são neutras. */
        if ((items[i].kind != EXP_FACT && items[i].kind != EXP_FEEDBACK) ||
            items[i].reward == 0.0f) {
            continue;
        }
        if (apply_content_experience(le, &items[i])) {
            applied++;
        } else {
            rejected++;
        }
    }
    if (le->model_lock != NULL) {
        pthread_mutex_unlock(le->model_lock);
    }
    pthread_mutex_lock(&le->lock);
    le->learned_count += applied;
    le->rejected_count += rejected;
    pthread_mutex_unlock(&le->lock);
    return applied;
}

/* Move a fila atual para um lote proprio. Novas experiencias podem ser
 * enfileiradas imediatamente enquanto o lote e aplicado. */
static Experience *retirar_pendentes(LearningEngine *le,
                                     unsigned int *count,
                                     int *running,
                                     unsigned long *generation)
{
    Experience *batch = NULL;
    unsigned int n = 0;
    size_t bytes = 0;

    if (count != NULL) {
        *count = 0;
    }
    if (running != NULL) {
        *running = 0;
    }
    if (generation != NULL) {
        *generation = 0;
    }
    if (le == NULL) {
        return NULL;
    }
    pthread_mutex_lock(&le->lock);
    if (running != NULL) {
        *running = le->running;
    }
    if (generation != NULL) {
        *generation = le->generation;
    }
    if (le->pending != NULL) {
        n = le->pending->count;
        bytes = (size_t)n * sizeof *batch;
        if (n > 0 && bytes / sizeof *batch == (size_t)n) {
            batch = malloc(bytes);
            if (batch != NULL) {
                memcpy(batch, le->pending->items, bytes);
                le->pending->count = 0;
            }
        }
    }
    pthread_mutex_unlock(&le->lock);
    if (count != NULL) {
        *count = batch != NULL ? n : 0;
    }
    return batch;
}

/* Loop da thread: aplica lotes sem bloquear quem registra experiencias. */
static void *learning_thread_fn(void *arg)
{
    LearningEngine *le = (LearningEngine *)arg;
    struct timespec espera_vazia = {0, LEARNING_ESPERA_VAZIA_NS};
    struct timespec espera_lote = {0, LEARNING_ESPERA_LOTE_NS};

    for (;;) {
        unsigned int count = 0;
        unsigned int pendentes = 0;
        unsigned long generation = 0;
        int running = 0;
        Experience *batch = retirar_pendentes(le, &count, &running,
                                              &generation);

        if (batch != NULL) {
            aplicar_lote(le, batch, count, generation);
            free(batch);
            nanosleep(&espera_lote, NULL);
            continue;
        }
        pthread_mutex_lock(&le->lock);
        pendentes = le->pending != NULL ? le->pending->count : 0;
        running = le->running;
        pthread_mutex_unlock(&le->lock);
        if (!running && pendentes == 0) {
            break;
        }
        /* Se a alocacao do lote falhar durante o encerramento, a thread
         * termina e stop tenta drenar a fila de forma sincrona. */
        if (!running && pendentes > 0) {
            break;
        }
        nanosleep(&espera_vazia, NULL);
    }
    return NULL;
}

/* Inicia a thread de aprendizado em segundo plano. */
void learning_engine_transaction_begin(LearningEngine *le)
{
    if (le != NULL) {
        pthread_mutex_lock(&le->submission_lock);
    }
}

void learning_engine_transaction_end(LearningEngine *le)
{
    if (le != NULL) {
        pthread_mutex_unlock(&le->submission_lock);
    }
}

int learning_engine_start_in_transaction(LearningEngine *le)
{
    int ok = 0;

    if (le == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lifecycle_lock);
    pthread_mutex_lock(&le->lock);
    if (le->running || le->thread_started) {
        pthread_mutex_unlock(&le->lock);
        pthread_mutex_unlock(&le->lifecycle_lock);
        return 0;
    }
    le->running = 1;
    if (pthread_create(&le->thread, NULL, learning_thread_fn, le) == 0) {
        le->thread_started = 1;
        ok = 1;
    } else {
        le->running = 0;
    }
    pthread_mutex_unlock(&le->lock);
    pthread_mutex_unlock(&le->lifecycle_lock);
    return ok;
}

int learning_engine_start(LearningEngine *le)
{
    int ok;

    if (le == NULL) {
        return 0;
    }
    learning_engine_transaction_begin(le);
    ok = learning_engine_start_in_transaction(le);
    learning_engine_transaction_end(le);
    return ok;
}

/* Para e junta a thread; experiencias que sobrarem sao aplicadas antes
 * do retorno, preservando o comportamento do encerramento anterior. */
void learning_engine_stop_in_transaction(LearningEngine *le)
{
    pthread_t thread;
    int join = 0;

    if (le == NULL) {
        return;
    }
    pthread_mutex_lock(&le->lifecycle_lock);
    pthread_mutex_lock(&le->lock);
    if (le->thread_started) {
        le->running = 0;
        thread = le->thread;
        join = 1;
    }
    pthread_mutex_unlock(&le->lock);
    if (join) {
        pthread_join(thread, NULL);
        pthread_mutex_lock(&le->lock);
        le->thread_started = 0;
        pthread_mutex_unlock(&le->lock);
        learning_apply_pending(le);
    }
    pthread_mutex_unlock(&le->lifecycle_lock);
}

void learning_engine_stop(LearningEngine *le)
{
    if (le == NULL) {
        return;
    }
    learning_engine_transaction_begin(le);
    learning_engine_stop_in_transaction(le);
    learning_engine_transaction_end(le);
}

void learning_engine_destroy(LearningEngine *le)
{
    if (le == NULL) {
        return;
    }
    learning_engine_stop(le);
    experience_log_destroy(le->pending);
    free(le->bindings);
    pthread_mutex_destroy(&le->submission_lock);
    pthread_mutex_destroy(&le->lifecycle_lock);
    pthread_mutex_destroy(&le->lock);
    free(le);
}

/* Envia uma experiencia para aprender em segundo plano. */
int learning_submit_experience(LearningEngine *le, const char *text, int kind,
                               float reward, unsigned long tick)
{
    int ok;

    if (le == NULL || le->pending == NULL) {
        return 0;
    }
    learning_engine_transaction_begin(le);
    ok = learning_submit_experience_in_transaction(le, text, kind, reward,
                                                  tick);
    learning_engine_transaction_end(le);
    return ok;
}

int learning_submit_experience_in_transaction(LearningEngine *le,
                                              const char *text, int kind,
                                              float reward,
                                              unsigned long tick)
{
    int ok;

    if (le == NULL || le->pending == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    ok = experience_add(le->pending, text, kind, reward, tick);
    pthread_mutex_unlock(&le->lock);
    return ok;
}

/* Quantas experiencias ja foram aprendidas. */
unsigned long learning_learned_count(LearningEngine *le)
{
    unsigned long total;

    if (le == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    total = le->learned_count;
    pthread_mutex_unlock(&le->lock);
    return total;
}

int learning_engine_is_running(LearningEngine *le)
{
    int running;

    if (le == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    running = le->running;
    pthread_mutex_unlock(&le->lock);
    return running;
}

/* Aplica imediatamente as experiencias pendentes (modo sincrono, p/ testes). */
unsigned int learning_apply_pending(LearningEngine *le)
{
    Experience *batch = NULL;
    unsigned int count = 0;
    unsigned int applied = 0;
    unsigned long generation = 0;
    int running = 0;

    if (le == NULL) {
        return 0;
    }
    batch = retirar_pendentes(le, &count, &running, &generation);
    (void)running;
    if (batch != NULL) {
        applied = aplicar_lote(le, batch, count, generation);
        free(batch);
    }
    return applied;
}

static unsigned long max_neuron_id(const NeuralNetwork *net)
{
    unsigned long maximum = 0;
    unsigned int i;

    for (i = 0; i < net->neuron_count; i++) {
        if (net->neurons[i].id > maximum) {
            maximum = net->neurons[i].id;
        }
    }
    return maximum;
}
