/* semantic_memory.c - Memoria semantica (Etapa 3).
 * Guarda fatos e conceitos na forma sujeito-relacao-objeto, com
 * confianca. Se nao sabe, diz que nao sabe (consulta devolve 0). */
#include "memory/semantic_memory.h"
#include "language/utf8_util.h"

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <math.h>
#include <limits.h>

#define SEMMEM_INFER_MAX_DEPTH 8
#define SEMMEM_INFER_MAX_STEPS 8192

typedef struct {
    const SemanticMemory *memory;
    char relation[32];
    char target[64];
    char path[SEMMEM_INFER_MAX_DEPTH + 1][64];
    unsigned int examined;
    unsigned int best_depth;
    float best_confidence;
    int found;
} InferContext;

static int campo_valido(const char *texto, size_t capacidade)
{
    size_t i;
    if (texto == NULL || capacidade == 0 || texto[0] == '\0') {
        return 0;
    }
    for (i = 0; i < capacidade; i++) {
        if (texto[i] == '\0') {
            return 1;
        }
        if (texto[i] == '|' || texto[i] == '\r' || texto[i] == '\n') {
            return 0;
        }
    }
    return 0;
}

static int normalizar_entidade(const char *input, char output[64])
{
    size_t start = 0;
    size_t end;
    size_t i;
    static const char *artigos[] = {
        "o ", "a ", "os ", "as ", "um ", "uma ", "uns ", "umas "
    };
    size_t artigo_count = sizeof(artigos) / sizeof(artigos[0]);

    output[0] = '\0';
    if (input == NULL) {
        return 0;
    }
    while (input[start] != '\0' && isspace((unsigned char)input[start])) {
        start++;
    }
    if (!utf8_casefold_copy_checked(input + start, output, 64, NULL)) {
        return 0;
    }
    end = strlen(output);
    while (end > 0 && isspace((unsigned char)output[end - 1])) {
        output[--end] = '\0';
    }

    for (i = 0; i < artigo_count; i++) {
        size_t n = strlen(artigos[i]);
        if (strncmp(output, artigos[i], n) == 0) {
            memmove(output, output + n, strlen(output + n) + 1);
            break;
        }
    }
    return output[0] != '\0';
}

static int relacao_e_categoria(const char *relation)
{
    return relation != NULL &&
           (utf8_casecmp(relation, "é") == 0 ||
            utf8_casecmp(relation, "são") == 0);
}

int semmem_relation_is_transitive(const char *relation)
{
    return relacao_e_categoria(relation) ||
           (relation != NULL && strcmp(relation, "faz parte de") == 0);
}

static int relacoes_compativeis(const char *wanted, const char *learned)
{
    if (relacao_e_categoria(wanted)) {
        return relacao_e_categoria(learned);
    }
    return wanted != NULL && learned != NULL &&
           utf8_casecmp(wanted, learned) == 0;
}

static int caminho_contem(const InferContext *ctx, const char *entity,
                          unsigned int depth)
{
    unsigned int i;
    for (i = 0; i <= depth; i++) {
        if (strcmp(ctx->path[i], entity) == 0) {
            return 1;
        }
    }
    return 0;
}

static void explorar_relacao_transitiva(InferContext *ctx,
                                        const char *current,
                                        unsigned int depth,
                                        float confidence)
{
    unsigned int i;
    if (depth >= SEMMEM_INFER_MAX_DEPTH ||
        ctx->examined >= SEMMEM_INFER_MAX_STEPS) {
        return;
    }
    for (i = 0; i < ctx->memory->count; i++) {
        const Fact *fact = &ctx->memory->facts[i];
        char subject[64];
        char object[64];
        float combined;

        if (!relacoes_compativeis(ctx->relation, fact->relation)) {
            continue;
        }
        if (!(fact->confidence > 0.0f)) {
            continue;
        }
        if (!normalizar_entidade(fact->subject, subject) ||
            strcmp(subject, current) != 0) {
            continue;
        }
        ctx->examined++;
        if (!normalizar_entidade(fact->object, object)) {
            continue;
        }
        combined = confidence * fact->confidence;
        if (strcmp(object, ctx->target) == 0) {
            if (!ctx->found || combined > ctx->best_confidence) {
                ctx->found = 1;
                ctx->best_confidence = combined;
                ctx->best_depth = depth + 1;
            }
            continue;
        }
        if (depth + 1 < SEMMEM_INFER_MAX_DEPTH &&
            !caminho_contem(ctx, object, depth)) {
            snprintf(ctx->path[depth + 1], sizeof(ctx->path[depth + 1]),
                     "%s", object);
            explorar_relacao_transitiva(ctx, object, depth + 1, combined);
        }
        if (ctx->examined >= SEMMEM_INFER_MAX_STEPS) {
            return;
        }
    }
}

SemanticMemory *semmem_create(void) {
    SemanticMemory *sm =
        (SemanticMemory *)calloc(1, sizeof(SemanticMemory));
    if (sm == NULL) {
        return NULL;
    }
    sm->capacity = 32;
    sm->facts = (Fact *)calloc(sm->capacity, sizeof(Fact));
    if (sm->facts == NULL) {
        free(sm);
        return NULL;
    }
    sm->count = 0;
    return sm;
}

void semmem_destroy(SemanticMemory *sm) {
    if (sm == NULL) {
        return;
    }
    free(sm->facts);
    free(sm);
}

int semmem_add_fact(SemanticMemory *sm, const char *subject,
                    const char *relation, const char *object,
                    float confidence) {
    return semmem_add_fact_typed(sm, subject, relation, object, confidence,
                                 SEMANTIC_ENTITY_UNKNOWN);
}

int semmem_add_fact_typed(SemanticMemory *sm, const char *subject,
                          const char *relation, const char *object,
                          float confidence, SemanticEntityType subject_type) {
    unsigned int i = 0;
    if (sm == NULL ||
        !campo_valido(subject, sizeof sm->facts[0].subject) ||
        !campo_valido(relation, sizeof sm->facts[0].relation) ||
        !campo_valido(object, sizeof sm->facts[0].object) ||
        !isfinite(confidence) ||
        (subject_type != SEMANTIC_ENTITY_UNKNOWN &&
         subject_type != SEMANTIC_ENTITY_CITY &&
         subject_type != SEMANTIC_ENTITY_COUNTRY) ||
        (subject_type == SEMANTIC_ENTITY_CITY &&
         (utf8_casecmp(relation, "é") != 0 ||
          (utf8_casecmp(object, "cidade") != 0 &&
           utf8_casecmp(object, "uma cidade") != 0))) ||
        (subject_type == SEMANTIC_ENTITY_COUNTRY &&
         (utf8_casecmp(relation, "é") != 0 ||
          (utf8_casecmp(object, "país") != 0 &&
           utf8_casecmp(object, "um país") != 0)))) {
        return 0;
    }
    if (confidence > 1.0f) {
        confidence = 1.0f;
    }
    if (confidence < 0.0f) {
        confidence = 0.0f;
    }
    /* Fato repetido: reforca a confianca em vez de duplicar. */
    for (i = 0; i < sm->count; i++) {
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0 &&
            strcmp(sm->facts[i].object, object) == 0) {
            if (subject_type != SEMANTIC_ENTITY_UNKNOWN &&
                sm->facts[i].subject_type != SEMANTIC_ENTITY_UNKNOWN &&
                sm->facts[i].subject_type != subject_type) {
                return 0;
            }
            if (confidence > sm->facts[i].confidence) {
                sm->facts[i].confidence = confidence;
            }
            if (sm->facts[i].subject_type == SEMANTIC_ENTITY_UNKNOWN) {
                sm->facts[i].subject_type = subject_type;
            }
            return 1;
        }
    }
    if (sm->count >= sm->capacity) {
        unsigned int nova;
        size_t bytes;
        Fact *novo;
        if (sm->capacity == 0 || sm->capacity > UINT_MAX / 2U) {
            return 0;
        }
        nova = sm->capacity * 2U;
        bytes = (size_t)nova * sizeof(Fact);
        if (bytes / sizeof(Fact) != (size_t)nova) {
            return 0;
        }
        novo = (Fact *)realloc(sm->facts, bytes);
        if (novo == NULL) {
            return 0;
        }
        sm->facts = novo;
        sm->capacity = nova;
    }
    strncpy(sm->facts[sm->count].subject, subject,
            sizeof(sm->facts[sm->count].subject) - 1);
    sm->facts[sm->count].subject[sizeof(sm->facts[sm->count].subject) - 1] =
        '\0';
    strncpy(sm->facts[sm->count].relation, relation,
            sizeof(sm->facts[sm->count].relation) - 1);
    sm->facts[sm->count].relation[sizeof(sm->facts[sm->count].relation) - 1] =
        '\0';
    strncpy(sm->facts[sm->count].object, object,
            sizeof(sm->facts[sm->count].object) - 1);
    sm->facts[sm->count].object[sizeof(sm->facts[sm->count].object) - 1] =
        '\0';
    sm->facts[sm->count].confidence = confidence;
    sm->facts[sm->count].subject_type = subject_type;
    sm->count++;
    return 1;
}

SemanticEntityType semmem_entity_type(const SemanticMemory *sm,
                                      const char *entity) {
    char wanted[64];
    SemanticEntityType found = SEMANTIC_ENTITY_UNKNOWN;
    unsigned int i;

    if (sm == NULL || entity == NULL || entity[0] == '\0') {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    if (!normalizar_entidade(entity, wanted)) {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    for (i = 0; i < sm->count; i++) {
        char subject[64];
        SemanticEntityType current = sm->facts[i].subject_type;

        if (sm->facts[i].confidence <= 0.0f ||
            current == SEMANTIC_ENTITY_UNKNOWN) {
            continue;
        }
        if (!normalizar_entidade(sm->facts[i].subject, subject) ||
            strcmp(subject, wanted) != 0) {
            continue;
        }
        if (found != SEMANTIC_ENTITY_UNKNOWN && found != current) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
        found = current;
    }
    return found;
}

int semmem_query(const SemanticMemory *sm, const char *subject,
                 const char *relation, char *out, int out_size) {
    unsigned int i = 0;
    const Fact *melhor = NULL;

    if (sm == NULL || subject == NULL || relation == NULL ||
        out == NULL || out_size <= 0) {
        return 0;
    }
    out[0] = '\0';
    for (i = 0; i < sm->count; i++) {
        if (utf8_casecmp(sm->facts[i].subject, subject) == 0 &&
            utf8_casecmp(sm->facts[i].relation, relation) == 0 &&
            sm->facts[i].confidence > 0.0f) {
            if (melhor == NULL ||
                sm->facts[i].confidence > melhor->confidence) {
                melhor = &sm->facts[i];
            }
        }
    }
    if (melhor == NULL) {
        return 0; /* nao sabe */
    }
    strncpy(out, melhor->object, (size_t)out_size - 1);
    out[out_size - 1] = '\0';
    return 1;
}

unsigned int semmem_count(const SemanticMemory *sm) {
    if (sm == NULL) {
        return 0;
    }
    return sm->count;
}

float semmem_fact_confidence(const SemanticMemory *sm, const char *subject,
                             const char *relation, const char *object) {
    unsigned int i = 0;

    if (sm == NULL || subject == NULL || relation == NULL ||
        object == NULL) {
        return -1.0f;
    }
    for (i = 0; i < sm->count; i++) {
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0 &&
            strcmp(sm->facts[i].object, object) == 0) {
            return sm->facts[i].confidence;
        }
    }
    return -1.0f;
}

int semmem_reinforce_fact(SemanticMemory *sm, const char *subject,
                          const char *relation, const char *object,
                          float delta) {
    unsigned int i = 0;
    if (sm == NULL ||
        !campo_valido(subject, sizeof sm->facts[0].subject) ||
        !campo_valido(relation, sizeof sm->facts[0].relation) ||
        !campo_valido(object, sizeof sm->facts[0].object) ||
        !isfinite(delta)) {
        return 0;
    }
    for (i = 0; i < sm->count; i++) {
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0 &&
            strcmp(sm->facts[i].object, object) == 0) {
            if (!isfinite(sm->facts[i].confidence)) {
                return 0;
            }
            sm->facts[i].confidence += delta;
            if (sm->facts[i].confidence > 1.0f) {
                sm->facts[i].confidence = 1.0f;
            }
            if (sm->facts[i].confidence < 0.0f) {
                sm->facts[i].confidence = 0.0f;
            }
            return 1;
        }
    }
    return 0;
}

int semmem_entails(const SemanticMemory *sm, const char *subject,
                   const char *relation, const char *object,
                   float *confidence, unsigned int *depth) {
    char wanted_subject[64];
    char wanted_object[64];
    int is_category;
    unsigned int i;
    InferContext ctx;

    if (confidence != NULL) {
        *confidence = 0.0f;
    }
    if (depth != NULL) {
        *depth = 0;
    }
    if (sm == NULL || subject == NULL || relation == NULL || object == NULL) {
        return 0;
    }
    if (!normalizar_entidade(subject, wanted_subject) ||
        !normalizar_entidade(object, wanted_object)) {
        return 0;
    }
    is_category = relacao_e_categoria(relation);

    /* Primeiro procura o fato exato. Relações que não são de categoria
     * nunca são encadeadas: por exemplo, "ama" não é transitiva. */
    for (i = 0; i < sm->count; i++) {
        const Fact *fact = &sm->facts[i];
        char fact_subject[64];
        char fact_object[64];
        int relation_matches = is_category
                                   ? relacao_e_categoria(fact->relation)
                                   : strcmp(fact->relation, relation) == 0;
        if (!relation_matches) {
            continue;
        }
        if (!(fact->confidence > 0.0f)) {
            continue;
        }
        if (!normalizar_entidade(fact->subject, fact_subject) ||
            !normalizar_entidade(fact->object, fact_object)) {
            continue;
        }
        if (strcmp(fact_subject, wanted_subject) == 0 &&
            strcmp(fact_object, wanted_object) == 0) {
            if (confidence != NULL) {
                *confidence = fact->confidence;
            }
            if (depth != NULL) {
                *depth = 1;
            }
            return 1;
        }
    }
    if (!semmem_relation_is_transitive(relation)) {
        return 0;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.memory = sm;
    snprintf(ctx.relation, sizeof(ctx.relation), "%s", relation);
    snprintf(ctx.target, sizeof(ctx.target), "%s", wanted_object);
    snprintf(ctx.path[0], sizeof(ctx.path[0]), "%s", wanted_subject);
    explorar_relacao_transitiva(&ctx, wanted_subject, 0, 1.0f);
    if (!ctx.found) {
        return 0;
    }
    if (confidence != NULL) {
        *confidence = ctx.best_confidence;
    }
    if (depth != NULL) {
        *depth = ctx.best_depth;
    }
    return 1;
}
