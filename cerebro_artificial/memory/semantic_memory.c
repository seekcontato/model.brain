/* semantic_memory.c - Memoria semantica (Etapa 3).
 * Guarda fatos e conceitos na forma sujeito-relacao-objeto, com
 * confianca. Se nao sabe, diz que nao sabe (consulta devolve 0). */
#include "memory/semantic_memory.h"

#include <stdlib.h>
#include <string.h>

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
    unsigned int i = 0;

    if (sm == NULL || subject == NULL || relation == NULL ||
        object == NULL) {
        return 0;
    }
    /* Fato repetido: reforca a confianca em vez de duplicar. */
    for (i = 0; i < sm->count; i++) {
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0 &&
            strcmp(sm->facts[i].object, object) == 0) {
            if (confidence > sm->facts[i].confidence) {
                sm->facts[i].confidence = confidence;
            }
            return 1;
        }
    }
    if (sm->count >= sm->capacity) {
        unsigned int nova = sm->capacity * 2;
        Fact *novo = (Fact *)realloc(sm->facts, nova * sizeof(Fact));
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
    if (sm->facts[sm->count].confidence > 1.0f) {
        sm->facts[sm->count].confidence = 1.0f;
    }
    if (sm->facts[sm->count].confidence < 0.0f) {
        sm->facts[sm->count].confidence = 0.0f;
    }
    sm->count++;
    return 1;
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
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0) {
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

    if (sm == NULL || subject == NULL || relation == NULL ||
        object == NULL) {
        return 0;
    }
    for (i = 0; i < sm->count; i++) {
        if (strcmp(sm->facts[i].subject, subject) == 0 &&
            strcmp(sm->facts[i].relation, relation) == 0 &&
            strcmp(sm->facts[i].object, object) == 0) {
            sm->facts[i].confidence += delta;
            if (sm->facts[i].confidence > 1.0f) {
                sm->facts[i].confidence = 1.0f;
            }
            return 1;
        }
    }
    return 0;
}
