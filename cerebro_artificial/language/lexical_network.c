/* lexical_network.c - Rede lexical (Etapa 2).
 * Cada palavra tem identidade propria (ID lexical). Palavras sao
 * normalizadas para minusculas ao entrar no lexico; repetir uma
 * palavra a reforca (mais usos, maior forca). */
#include "language/lexical_network.h"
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
    /* Letras acentuadas do Latin-1, exceto os sinais x e de divisao. */
    if (cp >= 0x00C0 && cp <= 0x00FF && cp != 0x00D7 && cp != 0x00F7) {
        return 1;
    }
    return 0;
}

/* Copia src para dst em minusculas, sem estourar o buffer e sem
 * cortar um caractere UTF-8 no meio. */
static void lower_copy(const char *src, char *dst, size_t dst_size) {
    size_t pos = 0;
    size_t i = 0;

    if (dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return;
    }
    while (src[i] != '\0') {
        unsigned int cp = 0;
        int consumed = utf8_decode_cp(src + i, &cp);
        int written = 0;
        char tmp[4];

        if (consumed <= 0) {
            break;
        }
        i += (size_t)consumed;
        cp = cp_to_lower(cp);
        written = utf8_encode_cp(cp, tmp, 4);
        if (written < 0) {
            continue;
        }
        /* Reserva 1 byte para o '\0'; se nao couber o caractere
         * inteiro, para sem cortar o UTF-8. */
        if (pos + (size_t)written >= dst_size) {
            break;
        }
        memcpy(dst + pos, tmp, (size_t)written);
        pos += (size_t)written;
    }
    dst[pos] = '\0';
}

Lexicon *lexicon_create(void) {
    Lexicon *lex = (Lexicon *)calloc(1, sizeof(Lexicon));
    if (lex == NULL) {
        return NULL;
    }
    lex->capacity = 64;
    lex->entries = (WordEntry *)calloc(lex->capacity, sizeof(WordEntry));
    if (lex->entries == NULL) {
        free(lex);
        return NULL;
    }
    lex->count = 0;
    lex->next_id = 1;
    return lex;
}

void lexicon_destroy(Lexicon *lex) {
    if (lex == NULL) {
        return;
    }
    free(lex->entries);
    free(lex);
}

unsigned long lexicon_add_word(Lexicon *lex, const char *word) {
    char normal[128];
    WordEntry *found = NULL;

    if (lex == NULL || word == NULL || word[0] == '\0') {
        return 0;
    }
    lower_copy(word, normal, sizeof(normal));
    if (normal[0] == '\0') {
        return 0;
    }
    found = lexicon_find(lex, normal);
    if (found != NULL) {
        /* Palavra conhecida: reforcada. */
        found->uses++;
        found->strength += 0.1f;
        if (found->strength > 1.0f) {
            found->strength = 1.0f;
        }
        return found->id;
    }
    if (lex->count >= lex->capacity) {
        unsigned int nova = lex->capacity * 2;
        WordEntry *novo = (WordEntry *)realloc(
            lex->entries, nova * sizeof(WordEntry));
        if (novo == NULL) {
            return 0;
        }
        lex->entries = novo;
        lex->capacity = nova;
    }
    lex->entries[lex->count].id = lex->next_id;
    lex->next_id++;
    snprintf(lex->entries[lex->count].word,
             sizeof(lex->entries[lex->count].word), "%s", normal);
    lex->entries[lex->count].uses = 1;
    lex->entries[lex->count].strength = 0.5f;
    lex->count++;
    return lex->entries[lex->count - 1].id;
}

WordEntry *lexicon_find(Lexicon *lex, const char *word) {
    char normal[128];
    unsigned int i = 0;

    if (lex == NULL || word == NULL) {
        return NULL;
    }
    lower_copy(word, normal, sizeof(normal));
    for (i = 0; i < lex->count; i++) {
        if (strcmp(lex->entries[i].word, normal) == 0) {
            return &lex->entries[i];
        }
    }
    return NULL;
}

WordEntry *lexicon_find_by_id(Lexicon *lex, unsigned long id) {
    unsigned int i = 0;

    if (lex == NULL || id == 0) {
        return NULL;
    }
    for (i = 0; i < lex->count; i++) {
        if (lex->entries[i].id == id) {
            return &lex->entries[i];
        }
    }
    return NULL;
}

void lexicon_learn_text(Lexicon *lex, const char *text) {
    char palavra[128];
    size_t plen = 0;
    size_t i = 0;

    if (lex == NULL || text == NULL) {
        return;
    }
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
            /* Acumula a letra (em minuscula) na palavra atual. */
            char tmp[4];
            int written = 0;

            cp = cp_to_lower(cp);
            written = utf8_encode_cp(cp, tmp, 4);
            if (written > 0 && plen + (size_t)written < sizeof(palavra)) {
                memcpy(palavra + plen, tmp, (size_t)written);
                plen += (size_t)written;
            }
        } else {
            /* Separador: fecha a palavra atual. */
            if (plen > 0) {
                palavra[plen] = '\0';
                lexicon_add_word(lex, palavra);
                plen = 0;
            }
        }
        i += (size_t)consumed;
    }
    if (plen > 0) {
        palavra[plen] = '\0';
        lexicon_add_word(lex, palavra);
    }
}

int lexicon_contains(Lexicon *lex, const char *word) {
    return lexicon_find(lex, word) != NULL;
}

unsigned int lexicon_count(const Lexicon *lex) {
    if (lex == NULL) {
        return 0;
    }
    return lex->count;
}

void lexicon_decay(Lexicon *lex, float amount) {
    unsigned int i = 0;

    if (lex == NULL || amount <= 0.0f) {
        return;
    }
    for (i = 0; i < lex->count; i++) {
        lex->entries[i].strength -= amount;
        if (lex->entries[i].strength < 0.0f) {
            lex->entries[i].strength = 0.0f;
        }
    }
}
