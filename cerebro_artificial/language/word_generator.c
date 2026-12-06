/* word_generator.c - Criacao de palavras novas (Etapa 2/5).
 * Combina silabas aprendidas das palavras conhecidas para propor
 * palavras que ainda nao existem no lexico. */
#include "language/word_generator.h"
#include <stdio.h>

#include "language/morphology.h"

#include <stdlib.h>
#include <string.h>

WordGenerator *wordgen_create(Lexicon *lex) {
    WordGenerator *wg = (WordGenerator *)calloc(1, sizeof(WordGenerator));
    if (wg == NULL) {
        return NULL;
    }
    wg->lex = lex;
    wg->syllable_count = 0;
    return wg;
}

void wordgen_destroy(WordGenerator *wg) {
    free(wg);
}

void wordgen_collect(WordGenerator *wg) {
    unsigned int i = 0;
    unsigned int j = 0;

    if (wg == NULL || wg->lex == NULL) {
        return;
    }
    wg->syllable_count = 0;
    for (i = 0; i < wg->lex->count; i++) {
        char silabas[16][16];
        int n = morph_split_syllables(wg->lex->entries[i].word, silabas,
                                      16);
        int s = 0;

        for (s = 0; s < n; s++) {
            int repetida = 0;
            if (silabas[s][0] == '\0') {
                continue;
            }
            for (j = 0; j < wg->syllable_count; j++) {
                if (strcmp(wg->syllables[j], silabas[s]) == 0) {
                    repetida = 1;
                    break;
                }
            }
            if (!repetida && wg->syllable_count < 512) {
                snprintf(wg->syllables[wg->syllable_count], 16, "%.15s",
                         silabas[s]);
                wg->syllable_count++;
            }
        }
    }
}

int wordgen_generate(WordGenerator *wg, char *out, int out_size) {
    int tentativas = 0;

    if (wg == NULL || out == NULL || out_size <= 0) {
        return 0;
    }
    out[0] = '\0';
    if (wg->syllable_count < 2) {
        return 0;
    }
    /* Tenta varias combinacoes ate achar uma palavra nova. */
    for (tentativas = 0; tentativas < 200; tentativas++) {
        char candidata[128];
        int n_silabas = 2 + (rand() % 2); /* 2 ou 3 silabas */
        int s = 0;

        candidata[0] = '\0';
        for (s = 0; s < n_silabas; s++) {
            unsigned int idx =
                (unsigned int)rand() % wg->syllable_count;
            strncat(candidata, wg->syllables[idx],
                    sizeof(candidata) - strlen(candidata) - 1);
        }
        if (candidata[0] == '\0') {
            continue;
        }
        if (wg->lex != NULL && lexicon_contains(wg->lex, candidata)) {
            continue;
        }
        strncpy(out, candidata, (size_t)out_size - 1);
        out[out_size - 1] = '\0';
        return 1;
    }
    return 0;
}

unsigned long wordgen_register(WordGenerator *wg, const char *word) {
    if (wg == NULL || wg->lex == NULL || word == NULL) {
        return 0;
    }
    return lexicon_add_word(wg->lex, word);
}

unsigned int wordgen_syllable_count(const WordGenerator *wg) {
    if (wg == NULL) {
        return 0;
    }
    return wg->syllable_count;
}
