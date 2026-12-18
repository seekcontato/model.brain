/* syntax_network.c - Rede sintatica (Etapa 2).
 * Aprende estruturas de frases do portugues: divide frases em
 * palavras, verifica a estrutura minima e monta frases simples. */
#include "language/syntax_network.h"
#include "language/utf8_util.h"

#include <stdio.h>
#include <string.h>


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
