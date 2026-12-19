/* dialogue_dataset.c - Corpus de respostas conversacionais sem fatos. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "communication/dialogue_dataset.h"

#include "core/brain.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIALOGUE_DATASET_MAX_ENTRIES 128u
#define DIALOGUE_DATASET_LINE_MAX 2048u
#define DIALOGUE_DATASET_INTENT_MAX 32u
#define DIALOGUE_DATASET_PROMPT_MAX 256u
#define DIALOGUE_DATASET_RESPONSE_MAX 1024u
#define DIALOGUE_DATASET_MAX_INTENTS 16u

typedef struct {
    char intent[DIALOGUE_DATASET_INTENT_MAX];
    char prompt[DIALOGUE_DATASET_PROMPT_MAX];
    char response[DIALOGUE_DATASET_RESPONSE_MAX];
} DialogueExample;

typedef struct {
    char intent[DIALOGUE_DATASET_INTENT_MAX];
    unsigned int next;
} DialogueCursor;

struct DialogueDataset {
    DialogueExample entries[DIALOGUE_DATASET_MAX_ENTRIES];
    unsigned int count;
    DialogueCursor cursors[DIALOGUE_DATASET_MAX_INTENTS];
    unsigned int cursor_count;
};

DialogueDataset *dialogue_dataset_create(void)
{
    return (DialogueDataset *)calloc(1, sizeof(DialogueDataset));
}

void dialogue_dataset_destroy(DialogueDataset *dataset)
{
    free(dataset);
}

static int copiar_campo(char *destino, size_t capacidade, const char *origem)
{
    size_t tamanho = 0;

    if (destino == NULL || capacidade == 0 || origem == NULL) {
        return 0;
    }
    tamanho = strlen(origem);
    if (tamanho == 0 || tamanho >= capacidade) {
        return 0;
    }
    memcpy(destino, origem, tamanho + 1u);
    return 1;
}

static int intent_valido(const char *intent)
{
    const unsigned char *p = (const unsigned char *)intent;

    if (p == NULL || *p == '\0') {
        return 0;
    }
    for (; *p != '\0'; p++) {
        if (!((*p >= 'a' && *p <= 'z') || *p == '_' || *p == '-')) {
            return 0;
        }
    }
    return 1;
}

DialogueDataset *dialogue_dataset_load_file(const char *path,
                                            unsigned int *loaded_entries)
{
    FILE *arquivo = NULL;
    DialogueDataset *novo = NULL;
    char linha[DIALOGUE_DATASET_LINE_MAX];
    int ok = 1;

    if (loaded_entries != NULL) {
        *loaded_entries = 0;
    }
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }
    arquivo = fopen(path, "r");
    if (arquivo == NULL) {
        return NULL;
    }
    novo = dialogue_dataset_create();
    if (novo == NULL) {
        fclose(arquivo);
        return NULL;
    }

    while (fgets(linha, sizeof linha, arquivo) != NULL) {
        size_t tamanho = strlen(linha);
        char *primeira = NULL;
        char *segunda = NULL;
        char *terceira = NULL;
        char *intent = NULL;
        char *prompt = NULL;
        char *response = NULL;

        if (tamanho == sizeof linha - 1u && linha[tamanho - 1u] != '\n' &&
            !feof(arquivo)) {
            ok = 0; /* Linha longa: não aceitar registro parcialmente lido. */
            break;
        }
        while (tamanho > 0 &&
               (linha[tamanho - 1u] == '\n' || linha[tamanho - 1u] == '\r')) {
            linha[--tamanho] = '\0';
        }
        if (tamanho == 0 || linha[0] == '#') {
            continue;
        }
        if (novo->count >= DIALOGUE_DATASET_MAX_ENTRIES) {
            ok = 0;
            break;
        }
        primeira = strchr(linha, '\t');
        if (primeira == NULL) {
            ok = 0;
            break;
        }
        *primeira = '\0';
        segunda = strchr(primeira + 1, '\t');
        if (segunda == NULL) {
            ok = 0;
            break;
        }
        *segunda = '\0';
        terceira = strchr(segunda + 1, '\t');
        if (terceira != NULL) {
            ok = 0;
            break;
        }
        intent = linha;
        prompt = primeira + 1;
        response = segunda + 1;
        if (!intent_valido(intent) ||
            !copiar_campo(novo->entries[novo->count].intent,
                          sizeof novo->entries[novo->count].intent, intent) ||
            !copiar_campo(novo->entries[novo->count].prompt,
                          sizeof novo->entries[novo->count].prompt, prompt) ||
            !copiar_campo(novo->entries[novo->count].response,
                          sizeof novo->entries[novo->count].response, response)) {
            ok = 0;
            break;
        }
        novo->count++;
    }
    if (ferror(arquivo)) {
        ok = 0;
    }
    if (fclose(arquivo) != 0) {
        ok = 0;
    }
    if (novo->count == 0) {
        ok = 0;
    }
    if (!ok) {
        dialogue_dataset_destroy(novo);
        return NULL;
    }
    if (loaded_entries != NULL) {
        *loaded_entries = novo->count;
    }
    return novo;
}

int brain_dialogue_dataset_load_file(struct Brain *brain, const char *path,
                                     unsigned int *loaded_entries)
{
    DialogueDataset *novo = NULL;
    DialogueDataset *antigo = NULL;
    unsigned int quantidade = 0;

    if (loaded_entries != NULL) {
        *loaded_entries = 0;
    }
    if (brain == NULL) {
        return 0;
    }
    novo = dialogue_dataset_load_file(path, &quantidade);
    if (novo == NULL) {
        return 0;
    }

    pthread_mutex_lock(&brain->lock);
    antigo = brain->dialogue_dataset;
    brain->dialogue_dataset = novo;
    pthread_mutex_unlock(&brain->lock);
    dialogue_dataset_destroy(antigo);

    if (loaded_entries != NULL) {
        *loaded_entries = quantidade;
    }
    return 1;
}

int dialogue_dataset_pick(DialogueDataset *dataset, const char *intent,
                          char *out, unsigned int out_size)
{
    unsigned int matches = 0;
    unsigned int target = 0;
    unsigned int index = 0;
    unsigned int i = 0;
    DialogueCursor *cursor = NULL;

    if (out != NULL && out_size > 0) {
        out[0] = '\0';
    }
    if (dataset == NULL || intent == NULL || out == NULL || out_size == 0) {
        return 0;
    }
    for (i = 0; i < dataset->count; i++) {
        if (strcmp(dataset->entries[i].intent, intent) == 0) {
            matches++;
        }
    }
    if (matches == 0) {
        return 0;
    }
    for (i = 0; i < dataset->cursor_count; i++) {
        if (strcmp(dataset->cursors[i].intent, intent) == 0) {
            cursor = &dataset->cursors[i];
            break;
        }
    }
    if (cursor == NULL) {
        if (dataset->cursor_count >= DIALOGUE_DATASET_MAX_INTENTS) {
            return 0;
        }
        cursor = &dataset->cursors[dataset->cursor_count++];
        snprintf(cursor->intent, sizeof cursor->intent, "%s", intent);
        cursor->next = 0;
    }
    target = cursor->next++ % matches;
    for (i = 0; i < dataset->count; i++) {
        if (strcmp(dataset->entries[i].intent, intent) != 0) {
            continue;
        }
        if (index++ == target) {
            size_t tamanho = strlen(dataset->entries[i].response);

            if (tamanho >= out_size) {
                return 0;
            }
            memcpy(out, dataset->entries[i].response, tamanho + 1u);
            return 1;
        }
    }
    return 0;
}

unsigned int dialogue_dataset_count(const DialogueDataset *dataset)
{
    return dataset != NULL ? dataset->count : 0;
}
