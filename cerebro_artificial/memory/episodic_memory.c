/* episodic_memory.c - Memoria episodica (Etapa 3).
 * Registra experiencias e eventos com o instante (tick) e a
 * importancia de cada episodio. */
#include "memory/episodic_memory.h"
#include <stdio.h>

#include <stdlib.h>
#include <string.h>

/* Minuscula ASCII (a busca ignora maiusculas/minusculas). */
static char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

/* 1 se termo aparece em texto (busca sem diferenciar maiusculas). */
static int contains_term(const char *texto, const char *termo) {
    size_t tlen = 0;
    size_t i = 0;

    if (texto == NULL || termo == NULL || termo[0] == '\0') {
        return 0;
    }
    tlen = strlen(termo);
    for (i = 0; texto[i] != '\0'; i++) {
        size_t j = 0;
        int casa = 1;
        for (j = 0; j < tlen; j++) {
            if (texto[i + j] == '\0' ||
                ascii_lower(texto[i + j]) != ascii_lower(termo[j])) {
                casa = 0;
                break;
            }
        }
        if (casa) {
            return 1;
        }
    }
    return 0;
}

EpisodicMemory *episodic_create(void) {
    EpisodicMemory *em =
        (EpisodicMemory *)calloc(1, sizeof(EpisodicMemory));
    if (em == NULL) {
        return NULL;
    }
    em->capacity = 32;
    em->episodes = (Episode *)calloc(em->capacity, sizeof(Episode));
    if (em->episodes == NULL) {
        free(em);
        return NULL;
    }
    em->count = 0;
    em->next_id = 1;
    return em;
}

void episodic_destroy(EpisodicMemory *em) {
    if (em == NULL) {
        return;
    }
    free(em->episodes);
    free(em);
}

unsigned long episodic_add(EpisodicMemory *em, const char *text,
                           unsigned long tick, float importance) {
    if (em == NULL || text == NULL) {
        return 0;
    }
    if (em->count >= em->capacity) {
        unsigned int nova = em->capacity * 2;
        Episode *novo = (Episode *)realloc(em->episodes,
                                           nova * sizeof(Episode));
        if (novo == NULL) {
            return 0;
        }
        em->episodes = novo;
        em->capacity = nova;
    }
    em->episodes[em->count].id = em->next_id;
    em->next_id++;
    strncpy(em->episodes[em->count].text, text,
            sizeof(em->episodes[em->count].text) - 1);
    em->episodes[em->count].text[sizeof(em->episodes[em->count].text) - 1] =
        '\0';
    em->episodes[em->count].tick = tick;
    em->episodes[em->count].importance = importance;
    if (em->episodes[em->count].importance > 1.0f) {
        em->episodes[em->count].importance = 1.0f;
    }
    if (em->episodes[em->count].importance < 0.0f) {
        em->episodes[em->count].importance = 0.0f;
    }
    em->count++;
    return em->episodes[em->count - 1].id;
}

int episodic_recall_recent(const EpisodicMemory *em, char out[][256],
                           int max_out) {
    int filled = 0;
    int i = 0;

    if (em == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    /* Do mais recente para o mais antigo. */
    for (i = (int)em->count - 1; i >= 0 && filled < max_out; i--) {
        snprintf(out[filled], 256, "%s", em->episodes[i].text);
        filled++;
    }
    return filled;
}

int episodic_search(const EpisodicMemory *em, const char *term,
                    char out[][256], int max_out) {
    int filled = 0;
    unsigned int i = 0;

    if (em == NULL || term == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    for (i = 0; i < em->count && filled < max_out; i++) {
        if (contains_term(em->episodes[i].text, term)) {
            snprintf(out[filled], 256, "%s", em->episodes[i].text);
            filled++;
        }
    }
    return filled;
}

unsigned int episodic_count(const EpisodicMemory *em) {
    if (em == NULL) {
        return 0;
    }
    return em->count;
}
