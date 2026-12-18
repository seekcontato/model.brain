/* text_polarity.h - utilidades lexicais conservadoras para texto.
 * Não interpreta escopo nem representa polaridade proposicional; apenas
 * identifica marcadores conhecidos para impedir que extratores afirmativos
 * promovam frases potencialmente negativas como fatos positivos. */
#ifndef CEREBRO_TEXT_POLARITY_H
#define CEREBRO_TEXT_POLARITY_H

#include <stddef.h>
#include <string.h>

static inline int language_text_is_word_byte(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Delimitadores UTF-8 comuns em português: espaços Unicode, aspas, travessões,
 * reticências e pontuação de largura cheia. Outros bytes não ASCII continuam
 * sendo tratados como parte de uma palavra. */
static inline size_t language_text_utf8_separator_width(const unsigned char *p)
{
    if (p == NULL || p[0] == '\0') {
        return 0;
    }
    if (p[0] == 0xc2 &&
        (p[1] == 0x85 || p[1] == 0xa0 || p[1] == 0xad || p[1] == 0xab ||
         p[1] == 0xb7 || p[1] == 0xbb)) {
        return 2;
    }
    if (p[0] == 0xe1 && p[1] == 0x9a && p[2] == 0x80) {
        return 3; /* U+1680 OGHAM SPACE MARK */
    }
    if (p[0] == 0xe2 && p[1] == 0x80) {
        unsigned char terceiro = p[2];

        if ((terceiro >= 0x80 && terceiro <= 0x8a) ||
            terceiro == 0x8b) {
            return 3;
        }
        if ((terceiro >= 0x90 && terceiro <= 0x95) ||
            terceiro == 0x98 || terceiro == 0x99 ||
            terceiro == 0x9a || terceiro == 0x9b ||
            terceiro == 0x9c || terceiro == 0x9d ||
            terceiro == 0x9e || terceiro == 0x9f ||
            terceiro == 0xa2 || terceiro == 0xa4 ||
            terceiro == 0xa5 || terceiro == 0xa6 || terceiro == 0xa7 ||
            terceiro == 0xa8 || terceiro == 0xa9 || terceiro == 0xaf) {
            return 3;
        }
        if (terceiro == 0xb9 || terceiro == 0xba) {
            return 3; /* U+2039/U+203A SINGLE ANGLE QUOTATION MARKS */
        }
    }
    if (p[0] == 0xe2 && p[1] == 0x81 && p[2] == 0x9f) {
        return 3;
    }
    if (p[0] == 0xe3 && p[1] == 0x80 &&
        (p[2] == 0x80 || p[2] == 0x81 || p[2] == 0x82)) {
        return 3;
    }
    if (p[0] == 0xef && p[1] == 0xbc) {
        switch (p[2]) {
        case 0x81: /* ！ */
        case 0x82: /* ＂ */
        case 0x87: /* ＇ */
        case 0x88: /* （ */
        case 0x89: /* ） */
        case 0x8c: /* ， */
        case 0x8d: /* － */
        case 0x8e: /* ． */
        case 0x9a: /* ： */
        case 0x9b: /* ； */
        case 0x9f: /* ？ */
            return 3;
        default:
            break;
        }
    }
    return 0;
}

/* Normaliza caixa ASCII/Latin-1 e remove marcas combinantes comuns (NFD).
 * A transformação só afeta o token temporário usado para comparar marcadores. */
static inline void language_text_lowercase_token(char *token)
{
    unsigned char *read = (unsigned char *)token;
    unsigned char *write = (unsigned char *)token;

    while (*read != '\0') {
        if ((read[0] == 0xcc && read[1] >= 0x80) ||
            (read[0] == 0xcd && read[1] >= 0x80 && read[1] <= 0xaf)) {
            read += 2;
        } else if (*read >= 'A' && *read <= 'Z') {
            *write++ = (unsigned char)(*read - 'A' + 'a');
            read++;
        } else if (read[0] == 0xc3 && read[1] >= 0x80 &&
                   read[1] <= 0x9e && read[1] != 0x97) {
            *write++ = read[0];
            *write++ = (unsigned char)(read[1] + 0x20u);
            read += 2;
        } else {
            *write++ = *read++;
        }
    }
    *write = '\0';
}

/* 1 se houver um marcador lexical conhecido de negação. A busca é
 * deliberadamente conservadora e não determina a que oração o marcador se
 * aplica. Tokens longos não são truncados para comparação. */
static inline int language_text_has_negation_marker(const char *text)
{
    static const char *markers[] = {
        "não", "nao", "nunca", "jamais", "nem", "sem", "nada",
        "nenhum", "nenhuma", "nenhuns", "nenhumas", "ninguém",
        "ninguem", "tampouco", NULL
    };
    const unsigned char *p = (const unsigned char *)text;
    char ante_anterior[64] = "";
    char anterior[64] = "";

    if (text == NULL) {
        return 0;
    }
    while (*p != '\0') {
        char token[64];
        size_t length = 0;
        int too_long = 0;
        int i = 0;
        size_t separator_width = 0;

        while (*p != '\0') {
            separator_width = language_text_utf8_separator_width(p);
            if (separator_width != 0) {
                p += separator_width;
            } else if (!language_text_is_word_byte(*p)) {
                p++;
            } else {
                break;
            }
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0') {
            separator_width = language_text_utf8_separator_width(p);
            if (separator_width != 0 || !language_text_is_word_byte(*p)) {
                break;
            }
            if (length + 1 < sizeof token) {
                token[length++] = (char)*p;
            } else {
                too_long = 1;
            }
            p++;
        }
        token[length] = '\0';
        if (too_long) {
            strcpy(ante_anterior, anterior);
            anterior[0] = '\0';
            continue;
        }
        language_text_lowercase_token(token);
        for (i = 0; markers[i] != NULL; i++) {
            if (strcmp(token, markers[i]) == 0) {
                return 1;
            }
        }
        if ((strcmp(token, "algum") == 0 || strcmp(token, "alguma") == 0) &&
            strcmp(ante_anterior, "de") == 0 &&
            (strcmp(anterior, "modo") == 0 ||
             strcmp(anterior, "forma") == 0 ||
             strcmp(anterior, "maneira") == 0 ||
             strcmp(anterior, "jeito") == 0)) {
            return 1;
        }
        if (strcmp(token, "alguma") == 0 &&
            (strcmp(ante_anterior, "em") == 0 ||
             strcmp(ante_anterior, "sob") == 0) &&
            (strcmp(anterior, "hipótese") == 0 ||
             strcmp(anterior, "hipotese") == 0)) {
            return 1;
        }
        strcpy(ante_anterior, anterior);
        strcpy(anterior, token);
    }
    return 0;
}

#endif
