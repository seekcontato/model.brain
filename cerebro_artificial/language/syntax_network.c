/* syntax_network.c - Rede sintatica (Etapa 2).
 * Aprende estruturas de frases do portugues: divide frases em
 * palavras, verifica a estrutura minima e monta frases simples. */
#include "language/syntax_network.h"

#include <stdio.h>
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

int syntax_split_words(const char *sentence, char words[][64],
                       int max_words) {
    int count = 0;
    size_t i = 0;
    size_t wlen = 0;

    if (sentence == NULL || words == NULL || max_words <= 0) {
        return 0;
    }
    words[0][0] = '\0';
    while (1) {
        unsigned int cp = 0;
        int consumed = 0;

        if (sentence[i] == '\0') {
            break;
        }
        consumed = utf8_decode_cp(sentence + i, &cp);
        if (consumed <= 0) {
            break;
        }
        if (cp_is_letter(cp)) {
            /* Acumula os bytes da letra na palavra atual, sem
             * cortar um caractere UTF-8 no meio. */
            if (count < max_words &&
                wlen + (size_t)consumed < 64) {
                memcpy(words[count] + wlen, sentence + i,
                       (size_t)consumed);
                wlen += (size_t)consumed;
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

int syntax_check_phrase(const char *sentence) {
    char words[16][64];
    int n = syntax_split_words(sentence, words, 16);
    return n >= 2;
}

void syntax_build_sentence(const char *subject, const char *verb,
                           const char *object, char *out, int out_size) {
    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (subject == NULL) {
        subject = "";
    }
    if (verb == NULL) {
        verb = "";
    }
    if (object == NULL || object[0] == '\0') {
        snprintf(out, (size_t)out_size, "%s %s", subject, verb);
    } else {
        snprintf(out, (size_t)out_size, "%s %s %s", subject, verb,
                 object);
    }
}
