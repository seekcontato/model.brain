/* autoregressive.c - Sistema autorregressivo (Etapa 5).
 * Preve a proxima palavra a partir das anteriores, usando bigramas
 * de palavras aprendidos de textos. Prever nao e raciocinar: este
 * modulo so gera sequencias. */
#include "language/autoregressive.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Decodifica um codepoint UTF-8. Devolve os bytes consumidos (>= 1). */
static int utf8_decode_cp(const char *s, unsigned int *cp) {
    unsigned char c0 = (unsigned char)s[0];
    if (c0 < 0x80) {
        *cp = c0;
        return 1;
    }
    if ((c0 & 0xE0) == 0xC0) {
        unsigned char c1 = (unsigned char)s[1];
        if ((c1 & 0xC0) != 0x80) {
            *cp = c0;
            return 1;
        }
        *cp = ((unsigned int)(c0 & 0x1F) << 6) |
              (unsigned int)(c1 & 0x3F);
        return 2;
    }
    if ((c0 & 0xF0) == 0xE0) {
        unsigned char c1 = (unsigned char)s[1];
        unsigned char c2 = (unsigned char)s[2];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
            *cp = c0;
            return 1;
        }
        *cp = ((unsigned int)(c0 & 0x0F) << 12) |
              ((unsigned int)(c1 & 0x3F) << 6) |
              (unsigned int)(c2 & 0x3F);
        return 3;
    }
    if ((c0 & 0xF8) == 0xF0) {
        unsigned char c1 = (unsigned char)s[1];
        unsigned char c2 = (unsigned char)s[2];
        unsigned char c3 = (unsigned char)s[3];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 ||
            (c3 & 0xC0) != 0x80) {
            *cp = c0;
            return 1;
        }
        *cp = ((unsigned int)(c0 & 0x07) << 18) |
              ((unsigned int)(c1 & 0x3F) << 12) |
              ((unsigned int)(c2 & 0x3F) << 6) |
              (unsigned int)(c3 & 0x3F);
        return 4;
    }
    *cp = c0;
    return 1;
}

/* Escreve o codepoint cp em UTF-8. Devolve os bytes escritos ou -1. */
static int utf8_encode_cp(unsigned int cp, char *out, int out_size) {
    if (cp < 0x80) {
        if (out_size < 1) {
            return -1;
        }
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        if (out_size < 2) {
            return -1;
        }
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        if (out_size < 3) {
            return -1;
        }
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    if (out_size < 4) {
        return -1;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* Minuscula de um codepoint (ASCII e acentos do portugues). */
static unsigned int cp_to_lower(unsigned int cp) {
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

/* 1 se o codepoint e uma letra (a-z, A-Z ou letra acentuada latina). */
static int cp_is_letter(unsigned int cp) {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
        return 1;
    }
    if (cp >= 0x00C0 && cp <= 0x00FF && cp != 0x00D7 && cp != 0x00F7) {
        return 1;
    }
    return 0;
}

/* Divide o texto em palavras (letras apenas, em minusculas).
 * Devolve a quantidade de palavras (ate max_words). */
int autoreg_dividir_palavras(const char *text, char words[][64],
                             int max_words) {
    int count = 0;
    size_t i = 0;
    size_t wlen = 0;

    if (text == NULL || words == NULL || max_words <= 0) {
        return 0;
    }
    words[0][0] = '\0';
    while (1) {
        unsigned int cp = 0;
        int consumed = 0;

        if (text[i] == '\0') {
            break;
        }
        consumed = utf8_decode_cp(text + i, &cp);
        if (consumed <= 0) {
            break;
        }
        if (cp_is_letter(cp)) {
            char tmp[4];
            int written = 0;

            cp = cp_to_lower(cp);
            written = utf8_encode_cp(cp, tmp, 4);
            if (count < max_words && written > 0 &&
                wlen + (size_t)written < 64) {
                memcpy(words[count] + wlen, tmp, (size_t)written);
                wlen += (size_t)written;
                words[count][wlen] = '\0';
            }
        } else {
            if (wlen > 0) {
                count++;
                wlen = 0;
                if (count < max_words) {
                    words[count][0] = '\0';
                }
            }
        }
        i += (size_t)consumed;
    }
    if (wlen > 0) {
        count++;
    }
    if (count > max_words) {
        count = max_words;
    }
    return count;
}

AutoReg *autoreg_create(Lexicon *lex) {
    AutoReg *ar = (AutoReg *)calloc(1, sizeof(AutoReg));
    if (ar == NULL) {
        return NULL;
    }
    ar->capacity = 128;
    ar->pairs = (WordBigram *)calloc(ar->capacity, sizeof(WordBigram));
    if (ar->pairs == NULL) {
        free(ar);
        return NULL;
    }
    ar->triple_capacity = 128;
    ar->triples = (WordTrigram *)calloc(ar->triple_capacity,
                                        sizeof(WordTrigram));
    if (ar->triples == NULL) {
        free(ar->pairs);
        free(ar);
        return NULL;
    }
    ar->count = 0;
    ar->triple_count = 0;
    ar->lex = lex;
    return ar;
}

void autoreg_destroy(AutoReg *ar) {
    if (ar == NULL) {
        return;
    }
    free(ar->pairs);
    free(ar->triples);
    free(ar);
}

void autoreg_train_text(AutoReg *ar, const char *text) {
    char words[256][64];
    int n = 0;
    int i = 0;

    if (ar == NULL || ar->lex == NULL || text == NULL) {
        return;
    }
    n = autoreg_dividir_palavras(text, words, 256);
    for (i = 0; i + 1 < n; i++) {
        unsigned long prev = lexicon_add_word(ar->lex, words[i]);
        unsigned long next = lexicon_add_word(ar->lex, words[i + 1]);
        unsigned int k = 0;
        int achou = 0;

        if (prev == 0 || next == 0) {
            continue;
        }
        for (k = 0; k < ar->count; k++) {
            if (ar->pairs[k].prev_id == prev &&
                ar->pairs[k].next_id == next) {
                ar->pairs[k].count++;
                achou = 1;
                break;
            }
        }
        if (achou) {
            continue;
        }
        if (ar->count >= ar->capacity) {
            unsigned int nova = ar->capacity * 2;
            WordBigram *novo = (WordBigram *)realloc(
                ar->pairs, nova * sizeof(WordBigram));
            if (novo == NULL) {
                return;
            }
            ar->pairs = novo;
            ar->capacity = nova;
        }
        ar->pairs[ar->count].prev_id = prev;
        ar->pairs[ar->count].next_id = next;
        ar->pairs[ar->count].count = 1;
        ar->count++;
    }
    /* Trigramas: as duas palavras anteriores preveem a proxima. */
    for (i = 0; i + 2 < n; i++) {
        unsigned long prev2 = lexicon_add_word(ar->lex, words[i]);
        unsigned long prev = lexicon_add_word(ar->lex, words[i + 1]);
        unsigned long next = lexicon_add_word(ar->lex, words[i + 2]);
        unsigned int k = 0;
        int achou = 0;

        if (prev2 == 0 || prev == 0 || next == 0) {
            continue;
        }
        for (k = 0; k < ar->triple_count; k++) {
            if (ar->triples[k].prev2_id == prev2 &&
                ar->triples[k].prev_id == prev &&
                ar->triples[k].next_id == next) {
                ar->triples[k].count++;
                achou = 1;
                break;
            }
        }
        if (achou) {
            continue;
        }
        if (ar->triple_count >= ar->triple_capacity) {
            unsigned int nova = ar->triple_capacity * 2;
            WordTrigram *novo = (WordTrigram *)realloc(
                ar->triples, nova * sizeof(WordTrigram));
            if (novo == NULL) {
                return;
            }
            ar->triples = novo;
            ar->triple_capacity = nova;
        }
        ar->triples[ar->triple_count].prev2_id = prev2;
        ar->triples[ar->triple_count].prev_id = prev;
        ar->triples[ar->triple_count].next_id = next;
        ar->triples[ar->triple_count].count = 1;
        ar->triple_count++;
    }
}

int autoreg_predict_next(AutoReg *ar, const char *prev_word,
                         char out_words[][64], float *out_probs,
                         int top_n) {
    WordEntry *prev = NULL;
    unsigned int idx[1024];
    unsigned int nidx = 0;
    unsigned long total = 0;
    unsigned int i = 0;
    unsigned int j = 0;
    int filled = 0;

    if (ar == NULL || ar->lex == NULL || prev_word == NULL ||
        out_words == NULL || out_probs == NULL || top_n <= 0) {
        return 0;
    }
    prev = lexicon_find(ar->lex, prev_word);
    if (prev == NULL) {
        return 0;
    }
    for (i = 0; i < ar->count && nidx < 1024; i++) {
        if (ar->pairs[i].prev_id == prev->id) {
            idx[nidx] = i;
            nidx++;
            total += ar->pairs[i].count;
        }
    }
    if (nidx == 0 || total == 0) {
        return 0;
    }
    /* Ordena por contagem decrescente (estavel nos empates). */
    for (i = 0; i < nidx; i++) {
        for (j = i + 1; j < nidx; j++) {
            if (ar->pairs[idx[j]].count > ar->pairs[idx[i]].count) {
                unsigned int tmp = idx[i];
                idx[i] = idx[j];
                idx[j] = tmp;
            }
        }
    }
    for (i = 0; i < nidx && filled < top_n; i++) {
        WordEntry *w = lexicon_find_by_id(ar->lex,
                                          ar->pairs[idx[i]].next_id);
        if (w == NULL) {
            continue;
        }
        snprintf(out_words[filled], 64, "%.63s", w->word);
        out_probs[filled] =
            (float)ar->pairs[idx[i]].count / (float)total;
        filled++;
    }
    return filled;
}

int autoreg_predict_next2(AutoReg *ar, const char *prev2_word,
                          const char *prev_word, char out_words[][64],
                          float *out_probs, int top_n) {
    WordEntry *prev2 = NULL;
    WordEntry *prev = NULL;
    unsigned int idx[1024];
    unsigned int nidx = 0;
    unsigned long total = 0;
    unsigned int i = 0;
    unsigned int j = 0;
    int filled = 0;

    if (ar == NULL || ar->lex == NULL || prev_word == NULL ||
        out_words == NULL || out_probs == NULL || top_n <= 0) {
        return 0;
    }
    /* Sem duas palavras de contexto, ou sem trigrama para elas, o
     * bigrama responde (backoff). */
    if (prev2_word == NULL || prev2_word[0] == '\0') {
        return autoreg_predict_next(ar, prev_word, out_words, out_probs,
                                    top_n);
    }
    prev2 = lexicon_find(ar->lex, prev2_word);
    prev = lexicon_find(ar->lex, prev_word);
    if (prev2 == NULL || prev == NULL) {
        return autoreg_predict_next(ar, prev_word, out_words, out_probs,
                                    top_n);
    }
    for (i = 0; i < ar->triple_count && nidx < 1024; i++) {
        if (ar->triples[i].prev2_id == prev2->id &&
            ar->triples[i].prev_id == prev->id) {
            idx[nidx] = i;
            nidx++;
            total += ar->triples[i].count;
        }
    }
    if (nidx == 0 || total == 0) {
        return autoreg_predict_next(ar, prev_word, out_words, out_probs,
                                    top_n);
    }
    /* Ordena por contagem decrescente (estavel nos empates). */
    for (i = 0; i < nidx; i++) {
        for (j = i + 1; j < nidx; j++) {
            if (ar->triples[idx[j]].count > ar->triples[idx[i]].count) {
                unsigned int tmp = idx[i];
                idx[i] = idx[j];
                idx[j] = tmp;
            }
        }
    }
    for (i = 0; i < nidx && filled < top_n; i++) {
        WordEntry *w = lexicon_find_by_id(ar->lex,
                                          ar->triples[idx[i]].next_id);
        if (w == NULL) {
            continue;
        }
        snprintf(out_words[filled], 64, "%.63s", w->word);
        out_probs[filled] =
            (float)ar->triples[idx[i]].count / (float)total;
        filled++;
    }
    return filled;
}

int autoreg_predict_trigram(AutoReg *ar, const char *prev2_word,
                            const char *prev_word, char out_words[][64],
                            float *out_probs, int top_n) {
    WordEntry *prev2 = NULL;
    WordEntry *prev = NULL;
    unsigned int idx[1024];
    unsigned int nidx = 0;
    unsigned long total = 0;
    unsigned int i = 0;
    unsigned int j = 0;
    int filled = 0;

    if (ar == NULL || ar->lex == NULL || prev2_word == NULL ||
        prev2_word[0] == '\0' || prev_word == NULL ||
        out_words == NULL || out_probs == NULL || top_n <= 0) {
        return 0;
    }
    prev2 = lexicon_find(ar->lex, prev2_word);
    prev = lexicon_find(ar->lex, prev_word);
    if (prev2 == NULL || prev == NULL) {
        return 0;
    }
    for (i = 0; i < ar->triple_count && nidx < 1024; i++) {
        if (ar->triples[i].prev2_id == prev2->id &&
            ar->triples[i].prev_id == prev->id) {
            idx[nidx] = i;
            nidx++;
            total += ar->triples[i].count;
        }
    }
    if (nidx == 0 || total == 0) {
        return 0; /* sem trigrama: sem backoff, a geracao para */
    }
    /* Ordena por contagem decrescente (estavel nos empates). */
    for (i = 0; i < nidx; i++) {
        for (j = i + 1; j < nidx; j++) {
            if (ar->triples[idx[j]].count > ar->triples[idx[i]].count) {
                unsigned int tmp = idx[i];
                idx[i] = idx[j];
                idx[j] = tmp;
            }
        }
    }
    for (i = 0; i < nidx && filled < top_n; i++) {
        WordEntry *w = lexicon_find_by_id(ar->lex,
                                          ar->triples[idx[i]].next_id);
        if (w == NULL) {
            continue;
        }
        snprintf(out_words[filled], 64, "%.63s", w->word);
        out_probs[filled] =
            (float)ar->triples[idx[i]].count / (float)total;
        filled++;
    }
    return filled;
}

void autoreg_generate(AutoReg *ar, const char *seed_word, int n_words,
                      char *out, int out_size) {
    char anterior2[64];
    char atual[64];
    int geradas = 0;

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (ar == NULL || seed_word == NULL || seed_word[0] == '\0' ||
        n_words <= 0) {
        return;
    }
    anterior2[0] = '\0';
    strncpy(atual, seed_word, sizeof(atual) - 1);
    atual[sizeof(atual) - 1] = '\0';
    strncpy(out, atual, (size_t)out_size - 1);
    out[out_size - 1] = '\0';
    geradas = 1;
    while (geradas < n_words) {
        char proximas[8][64];
        float probs[8];
        int n = autoreg_predict_next2(ar, anterior2, atual, proximas,
                                      probs, 1);

        if (n <= 0) {
            break;
        }
        strncat(out, " ", (size_t)out_size - strlen(out) - 1);
        strncat(out, proximas[0],
                (size_t)out_size - strlen(out) - 1);
        snprintf(anterior2, sizeof anterior2, "%s", atual);
        strncpy(atual, proximas[0], sizeof(atual) - 1);
        atual[sizeof(atual) - 1] = '\0';
        geradas++;
    }
}

unsigned int autoreg_pair_count(const AutoReg *ar) {
    if (ar == NULL) {
        return 0;
    }
    return ar->count;
}

void autoreg_limpar(AutoReg *ar)
{
    if (ar == NULL) {
        return;
    }
    ar->count = 0;
    ar->triple_count = 0;
}

unsigned int autoreg_triple_count(const AutoReg *ar)
{
    if (ar == NULL) {
        return 0;
    }
    return ar->triple_count;
}

void autoreg_restore_pair(AutoReg *ar, const char *prev_word,
                          const char *next_word, unsigned long min_count) {
    unsigned long prev = 0;
    unsigned long next = 0;
    unsigned int k = 0;

    if (ar == NULL || ar->lex == NULL || prev_word == NULL ||
        next_word == NULL || min_count == 0) {
        return;
    }
    /* Busca sem reforcar: lexicon_add_word somaria usos/forca a cada
     * par restaurado e inflaria o lexico. So adiciona se nao existir. */
    {
        WordEntry *ep = lexicon_find(ar->lex, prev_word);
        WordEntry *en = lexicon_find(ar->lex, next_word);

        prev = ep != NULL ? ep->id : lexicon_add_word(ar->lex, prev_word);
        next = en != NULL ? en->id : lexicon_add_word(ar->lex, next_word);
    }
    if (prev == 0 || next == 0) {
        return;
    }
    for (k = 0; k < ar->count; k++) {
        if (ar->pairs[k].prev_id == prev &&
            ar->pairs[k].next_id == next) {
            if (ar->pairs[k].count < min_count) {
                ar->pairs[k].count = min_count;
            }
            return;
        }
    }
    if (ar->count >= ar->capacity) {
        unsigned int nova = ar->capacity * 2;
        WordBigram *novo = (WordBigram *)realloc(
            ar->pairs, nova * sizeof(WordBigram));
        if (novo == NULL) {
            return;
        }
        ar->pairs = novo;
        ar->capacity = nova;
    }
    ar->pairs[ar->count].prev_id = prev;
    ar->pairs[ar->count].next_id = next;
    ar->pairs[ar->count].count = min_count;
    ar->count++;
}
