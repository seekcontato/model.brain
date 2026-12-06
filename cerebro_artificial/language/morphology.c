/* morphology.h - Rede morfologica (Etapa 2).
 * Aprende silabas, prefixos, sufixos e radicais do portugues com
 * regras simples baseadas em grupos de vogais. */
#include "language/morphology.h"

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

/* 1 se o codepoint e uma vogal (com ou sem acento). */
static int cp_is_vowel(unsigned int cp) {
    cp = cp_to_lower(cp);
    switch (cp) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 0x00E1: case 0x00E0: case 0x00E2: case 0x00E3:
        case 0x00E9: case 0x00EA: case 0x00ED:
        case 0x00F3: case 0x00F4: case 0x00F5:
        case 0x00FA: case 0x00FC:
            return 1;
        default:
            return 0;
    }
}

/* Copia bytes [inicio, fim) de src para dst sem estourar o buffer
 * e sem cortar um caractere UTF-8 no meio. */
static void copy_range_safe(const char *src, size_t inicio, size_t fim,
                            char *dst, size_t dst_size) {
    size_t n = 0;
    size_t i = 0;

    if (dst_size == 0) {
        return;
    }
    if (fim > inicio) {
        n = fim - inicio;
    }
    /* Nao corta um caractere UTF-8: recua ate um byte inicial. */
    while (n > 0 && n > dst_size - 1) {
        n--;
    }
    while (n > 0 && (src[inicio + n - 1] & 0xC0) == 0x80) {
        n--;
    }
    for (i = 0; i < n; i++) {
        dst[i] = src[inicio + i];
    }
    dst[n] = '\0';
}

/* Decodifica a palavra em codepoints. Preenche cps[], bytes[] (byte
 * inicial de cada codepoint) e devolve a quantidade. Maximo 256. */
static int decode_word(const char *word, unsigned int *cps, size_t *bytes,
                       int max_cp) {
    int n = 0;
    size_t i = 0;

    while (word[i] != '\0' && n < max_cp) {
        unsigned int cp = 0;
        int consumed = utf8_decode_cp(word + i, &cp);
        if (consumed <= 0) {
            break;
        }
        cps[n] = cp;
        bytes[n] = i;
        n++;
        i += (size_t)consumed;
    }
    return n;
}

/* 1 se as duas consoantes formam um ataque silabico inseparavel:
 * digrafos (ch, lh, nh, qu, gu) ou encontro consonantal
 * (br, cr, dr, fr, gr, pr, tr, vr, bl, cl, fl, gl, pl). */
static int ataque_inseparavel(unsigned int c1, unsigned int c2) {
    c1 = cp_to_lower(c1);
    c2 = cp_to_lower(c2);
    if ((c1 == 'c' && c2 == 'h') || (c1 == 'l' && c2 == 'h') ||
        (c1 == 'n' && c2 == 'h') || (c1 == 'q' && c2 == 'u') ||
        (c1 == 'g' && c2 == 'u')) {
        return 1;
    }
    if (c2 == 'r' || c2 == 'l') {
        return c1 == 'b' || c1 == 'c' || c1 == 'd' || c1 == 'f' ||
               c1 == 'g' || c1 == 'p' || c1 == 't' || c1 == 'v';
    }
    return 0;
}

int morph_split_syllables(const char *word, char syllables[][16],
                          int max_syllables) {
    unsigned int cps[256];
    size_t bytes[256];
    int n = 0;
    int limites[256]; /* indices de codepoint onde comeca cada silaba */
    int nlim = 0;
    int i = 0;
    int s = 0;

    if (word == NULL || syllables == NULL || max_syllables <= 0) {
        return 0;
    }
    n = decode_word(word, cps, bytes, 256);
    if (n == 0) {
        return 0;
    }
    limites[nlim++] = 0;
    /* Para cada par de grupos de vogais, decide onde cortar:
     * 0 consoantes entre grupos -> corta logo apos a vogal;
     * 1 consoante -> ela abre a proxima silaba;
     * 2+ consoantes -> se as duas ultimas formam ataque inseparavel
     * (ch, lh, nh, qu, gu, br, tr...), abrem a proxima silaba;
     * senao, a primeira consoante fecha a silaba anterior. */
    i = 0;
    while (i < n) {
        int fim_grupo = 0;
        int inicio_prox = 0;
        int fim_prox = 0;
        int j = 0;
        int k = 0;

        if (!cp_is_vowel(cps[i])) {
            i++;
            continue;
        }
        fim_grupo = i;
        while (fim_grupo + 1 < n && cp_is_vowel(cps[fim_grupo + 1])) {
            fim_grupo++;
        }
        /* Procura o proximo grupo de vogais. */
        inicio_prox = -1;
        for (j = fim_grupo + 1; j < n; j++) {
            if (cp_is_vowel(cps[j])) {
                inicio_prox = j;
                break;
            }
        }
        if (inicio_prox < 0) {
            break; /* nao ha outro grupo: resto fica na silaba atual */
        }
        fim_prox = inicio_prox;
        while (fim_prox + 1 < n && cp_is_vowel(cps[fim_prox + 1])) {
            fim_prox++;
        }
        k = inicio_prox - fim_grupo - 1; /* consoantes entre os grupos */
        if (k == 0) {
            limites[nlim++] = fim_grupo + 1;
        } else if (k == 1) {
            /* Uma consoante sozinha abre a proxima silaba. */
            limites[nlim++] = inicio_prox - 1;
        } else if (ataque_inseparavel(cps[inicio_prox - 2],
                                      cps[inicio_prox - 1])) {
            /* As duas ultimas consoantes formam um ataque inseparavel
             * (ex.: "ch" em ca-chorro): abrem a proxima silaba. */
            limites[nlim++] = inicio_prox - 2;
        } else {
            /* Senao, a primeira consoante fecha a silaba anterior
             * (ex.: "rr" em chor-ro, "rq" em par-que). */
            limites[nlim++] = inicio_prox - k + 1;
        }
        i = inicio_prox; /* o segundo grupo vira o primeiro do proximo par */
    }
    /* Escreve cada silaba (do limite ate o proximo limite ou o fim). */
    for (s = 0; s < nlim && s < max_syllables; s++) {
        size_t inicio_b = bytes[limites[s]];
        size_t fim_b = 0;
        if (s + 1 < nlim) {
            fim_b = bytes[limites[s + 1]];
        } else {
            fim_b = strlen(word);
        }
        copy_range_safe(word, inicio_b, fim_b, syllables[s], 16);
    }
    return s;
}

void morph_prefix(const char *word, int n, char *out, int out_size) {
    unsigned int cps[256];
    size_t bytes[256];
    int total = 0;
    size_t fim_b = 0;

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (word == NULL || n <= 0) {
        return;
    }
    total = decode_word(word, cps, bytes, 256);
    if (total == 0) {
        return;
    }
    if (n >= total) {
        fim_b = strlen(word);
    } else {
        fim_b = bytes[n];
    }
    copy_range_safe(word, 0, fim_b, out, (size_t)out_size);
}

void morph_suffix(const char *word, int n, char *out, int out_size) {
    unsigned int cps[256];
    size_t bytes[256];
    int total = 0;
    size_t inicio_b = 0;

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (word == NULL || n <= 0) {
        return;
    }
    total = decode_word(word, cps, bytes, 256);
    if (total == 0) {
        return;
    }
    if (n >= total) {
        inicio_b = 0;
    } else {
        inicio_b = bytes[total - n];
    }
    copy_range_safe(word, inicio_b, strlen(word), out, (size_t)out_size);
}

/* Sufixos conhecidos, do mais longo para o mais curto. "cao" cobre
 * tambem a grafia sem acento de "cao". */
static const char *morph_suffixes[] = {
    "mente", "zinho",
    "ando", "endo", "indo", "inho",
    "cao", "ar", "er", "ir",
    "a", "o", "e", "s"
};

void morph_stem(const char *word, char *out, int out_size) {
    char copia[128];
    size_t wlen = 0;
    size_t i = 0;

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (word == NULL || word[0] == '\0') {
        return;
    }
    strncpy(copia, word, sizeof(copia) - 1);
    copia[sizeof(copia) - 1] = '\0';
    wlen = strlen(copia);

    /* "cao" (com cedilha) e tratado a parte: o sufixo tem 5 bytes
     * em UTF-8 (c=2, a=2, o=1). */
    if (wlen >= 5) {
        const char *cao = copia + wlen - 5;
        if (memcmp(cao, "\xC3\xA7\xC3\xA3o", 5) == 0) {
            unsigned int cps[256];
            size_t bytes[256];
            int total = decode_word(copia, cps, bytes, 256);
            if (total - 3 >= 2) {
                copy_range_safe(copia, 0, bytes[total - 3], out,
                                (size_t)out_size);
                return;
            }
        }
    }
    for (i = 0; i < sizeof(morph_suffixes) / sizeof(morph_suffixes[0]); i++) {
        size_t slen = strlen(morph_suffixes[i]);
        if (wlen > slen &&
            strcmp(copia + wlen - slen, morph_suffixes[i]) == 0) {
            unsigned int cps[256];
            size_t bytes[256];
            int total = decode_word(copia, cps, bytes, 256);
            int corte = 0;
            int j = 0;
            int resto = total;

            /* Conta quantos codepoints o sufixo ocupa. */
            {
                size_t p = wlen - slen;
                while (p < wlen) {
                    unsigned int cp = 0;
                    int cons = utf8_decode_cp(copia + p, &cp);
                    if (cons <= 0) {
                        break;
                    }
                    p += (size_t)cons;
                    corte++;
                }
            }
            resto = total - corte;
            /* So corta se sobrarem ao menos 2 caracteres no radical. */
            if (resto >= 2) {
                copy_range_safe(copia, 0, bytes[resto], out,
                                (size_t)out_size);
                return;
            }
            (void)j;
        }
    }
    /* Nenhum sufixo conhecido: o radical e a propria palavra. */
    strncpy(out, copia, (size_t)out_size - 1);
    out[out_size - 1] = '\0';
}

int morph_is_infinitive(const char *word) {
    size_t len = 0;

    if (word == NULL) {
        return 0;
    }
    len = strlen(word);
    if (len < 2) {
        return 0;
    }
    if (word[len - 1] != 'r') {
        return 0;
    }
    return word[len - 2] == 'a' || word[len - 2] == 'e' ||
           word[len - 2] == 'i';
}
