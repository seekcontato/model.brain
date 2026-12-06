/* vocabulary_storage.c - Persistencia do vocabulario (Etapa 10).
 * Formato texto legivel: uma palavra por linha, "palavra usos forca".
 * Em pt-BR. */
#include "storage/vocabulary_storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Salva o lexico em arquivo texto. Devolve 1 se ok. */
int vocabulary_storage_save(const Lexicon *lex, const char *path)
{
    FILE *f = NULL;
    unsigned int i = 0;

    if (lex == NULL || path == NULL) {
        return 0;
    }
    f = fopen(path, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < lex->count; i++) {
        fprintf(f, "%s %lu %f\n", lex->entries[i].word,
                lex->entries[i].uses, (double)lex->entries[i].strength);
    }
    if (fclose(f) != 0) {
        return 0;
    }
    return 1;
}

/* Carrega o lexico de um arquivo texto. Devolve o lexico ou NULL. */
Lexicon *vocabulary_storage_load(const char *path)
{
    FILE *f = NULL;
    Lexicon *lex = NULL;
    char linha[256];

    if (path == NULL) {
        return NULL;
    }
    f = fopen(path, "r");
    if (f == NULL) {
        return NULL;
    }
    lex = lexicon_create();
    if (lex == NULL) {
        fclose(f);
        return NULL;
    }
    while (fgets(linha, (int)sizeof linha, f) != NULL) {
        char palavra[128];
        unsigned long usos = 0;
        float forca = 0.0f;
        WordEntry *entrada = NULL;

        if (sscanf(linha, "%127s %lu %f", palavra, &usos, &forca) != 3) {
            continue; /* linha mal formada: ignora */
        }
        lexicon_add_word(lex, palavra);
        entrada = lexicon_find(lex, palavra);
        if (entrada != NULL) {
            entrada->uses = usos;
            entrada->strength = forca;
        }
    }
    fclose(f);
    return lex;
}
