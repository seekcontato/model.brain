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

/* ---------- Radical para comparacao e abreviacoes (1.2.0) ---------- */

/* Escreve o codepoint cp em UTF-8. Devolve os bytes escritos ou -1. */
static int utf8_encode_cp_local(unsigned int cp, char *out, int out_size) {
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
    if (out_size < 3) {
        return -1;
    }
    out[0] = (char)(0xE0 | (cp >> 12));
    out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
}

/* Dobra um codepoint: minuscula e sem acento (a == á == à == â == ã,
 * e == é == ê, i == í, o == ó == ô == õ, u == ú == ü, c == ç). So
 * serve para comparar: a palavra exibida na resposta continua com
 * a grafia original aprendida. */
static unsigned int cp_fold(unsigned int cp) {
    cp = cp_to_lower(cp);
    switch (cp) {
        case 0x00E1: case 0x00E0: case 0x00E2: case 0x00E3:
        case 0x00E4: case 0x00E5:
            return 'a';
        case 0x00E9: case 0x00E8: case 0x00EA: case 0x00EB:
            return 'e';
        case 0x00ED: case 0x00EC: case 0x00EE: case 0x00EF:
            return 'i';
        case 0x00F3: case 0x00F2: case 0x00F4: case 0x00F5:
        case 0x00F6:
            return 'o';
        case 0x00FA: case 0x00F9: case 0x00FB: case 0x00FC:
            return 'u';
        case 0x00E7:
            return 'c';
        default:
            return cp;
    }
}

/* Quantos codepoints tem a palavra. */
static int contar_codepoints(const char *word) {
    unsigned int cps[256];
    size_t bytes[256];

    if (word == NULL) {
        return 0;
    }
    return decode_word(word, cps, bytes, 256);
}

/* Sufixos de flexao, do mais longo para o mais curto: o mais longo
 * tem que ser testado antes ("ando" antes de "o", senao "cantando"
 * perderia so o "o" e viraria "cantand"). */
static const char *radical_suffixes[] = {
    "ando", "endo", "indo", "aram", "eram", "iram", "ado", "ido",
    "ava", "aria", "ei", "ou", "am", "em", "ar", "er", "ir", "or",
    "a", "o", "e"
};

void morph_radical(const char *word, char *out, int out_size) {
    unsigned int cps[256];
    size_t bytes[256];
    int total = 0;
    int n = 0;
    int i = 0;
    size_t usado = 0;

    (void)bytes;
    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (word == NULL || word[0] == '\0') {
        return;
    }
    total = decode_word(word, cps, bytes, 256);
    if (total == 0) {
        return;
    }
    /* Dobra os codepoints (minuscula, sem acento). */
    for (i = 0; i < total; i++) {
        cps[i] = cp_fold(cps[i]);
    }
    n = total;
    if (n < 4) {
        /* Palavra curta demais: o radical e ela mesma. */
        for (i = 0; i < n; i++) {
            char tmp[4];
            int w = utf8_encode_cp_local(cps[i], tmp, 4);

            if (w > 0 && usado + (size_t)w < (size_t)out_size) {
                memcpy(out + usado, tmp, (size_t)w);
                usado += (size_t)w;
            }
        }
        out[usado] = '\0';
        return;
    }
    /* Plural: tira o -s final (so quando sobra palavra com 4+
     * letras: "gatos" -> "gato", "paris" -> "pari"). */
    if (n >= 5 && cps[n - 1] == 's') {
        n--;
    }
    /* Flexao: tira o sufixo mais longo que casar, desde que restem
     * ao menos 3 letras no radical ("funcionar" -> "funcion",
     * "cantando" -> "cant", "dormem" -> "dorm"). */
    for (i = 0;
         i < (int)(sizeof(radical_suffixes) /
                   sizeof(radical_suffixes[0]));
         i++) {
        const char *suf = radical_suffixes[i];
        size_t slen = strlen(suf);
        int resto = n - (int)slen;
        size_t k = 0;
        int casa = 0;

        if (resto < 3) {
            continue;
        }
        casa = 1;
        for (k = 0; k < slen; k++) {
            if (cps[resto + (int)k] != (unsigned char)suf[k]) {
                casa = 0;
                break;
            }
        }
        if (casa) {
            n = resto;
            break;
        }
    }
    for (i = 0; i < n; i++) {
        char tmp[4];
        int w = utf8_encode_cp_local(cps[i], tmp, 4);

        if (w > 0 && usado + (size_t)w < (size_t)out_size) {
            memcpy(out + usado, tmp, (size_t)w);
            usado += (size_t)w;
        }
    }
    out[usado] = '\0';
}

/* 1 se a palavra e de funcao (definida abaixo). */
static int eh_palavra_funcao_radical(const char *palavra);
/* 1 se as caudas (o que sobra da palavra depois do radical) sao
 * flexoes do mesmo paradigma (definida abaixo). */
static int caudas_compativeis(const char *a, const char *ra,
                              const char *b, const char *rb);

int morph_mesmo_radical(const char *a, const char *b) {
    char ra[64];
    char rb[64];
    if (a == NULL || b == NULL || a[0] == '\0' || b[0] == '\0') {
        return 0;
    }
    if (strcmp(a, b) == 0) {
        return 1;
    }
    if (contar_codepoints(a) < 4 || contar_codepoints(b) < 4) {
        return 0;
    }
    /* Palavras de funcao nao casam por radical: "como" (pergunta)
     * e "come"/"comer" (verbo) tem o mesmo radical "com", e "para"
     * (preposicao) e "parar" tem o mesmo radical "par". Sem essa
     * trava, "o que o gato come?" casava com "Como você funciona?"
     * e gerava a resposta errada. */
    if (eh_palavra_funcao_radical(a) || eh_palavra_funcao_radical(b)) {
        return 0;
    }
    morph_radical(a, ra, sizeof ra);
    morph_radical(b, rb, sizeof rb);
    if (contar_codepoints(ra) < 3 || contar_codepoints(rb) < 3) {
        return 0;
    }
    if (strcmp(ra, rb) != 0) {
        return 0;
    }
    /* Mesmo radical nao basta: as caudas (o que sobra depois do
     * radical) tem que ser flexoes do mesmo paradigma. "frança" e
     * "francês" tem o mesmo radical "franc", mas as caudas "a" e
     * "es" sao de paradigmas diferentes (pais x adjetivo de origem)
     * — sem essa trava, "qual é a capital da frança?" era dado
     * como conhecido por causa de "O francês é uma língua." e
     * gerava a capital errada em vez de "não sei". */
    return caudas_compativeis(a, ra, b, rb);
}

/* 1 se a palavra e de funcao (pergunta, preposicao, pronome,
 * adverbio): ela nao casa por radical com palavra de conteudo.
 * A comparacao usa a forma dobrada (minuscula, sem acento), para
 * casar tanto "você" quanto "voce". */
static int eh_palavra_funcao_radical(const char *palavra) {
    static const char *lista[] = {
        "como", "para", "sobre", "entre", "quando", "onde", "quem",
        "qual", "quais", "quanto", "quantos", "quantas", "nada",
        "ninguem", "alguem", "algo", "tanto", "mesmo", "mesma",
        "outro", "outra", "cada", "todo", "todos", "antes", "depois",
        "agora", "hoje", "ontem", "entao", "tambem", "ainda", "nunca",
        "sempre", "isto", "isso", "esse", "essa", "este", "esta",
        "aquele", "aquela", "aquilo", "desse", "dessa", "deste",
        "desta", "daquele", "daquela", "nesse", "nessa", "neste",
        "nesta", "naquele", "naquela", "minha", "minhas", "teus",
        "tuas", "seus", "suas", "nosso", "nossa", "deles", "delas",
        "voce", "eles", "elas", "por", "sem", "com", "mas", "que",
        "se", "de", "em", "ao", "pelo", "pela", "ja", "nao", "sim",
        "so", NULL
    };
    char dobra[64];
    size_t usado = 0;
    size_t p = 0;
    int i = 0;

    if (palavra == NULL) {
        return 0;
    }
    while (palavra[p] != '\0' && usado + 1 < sizeof dobra) {
        unsigned int cp = 0;
        int cons = utf8_decode_cp(palavra + p, &cp);
        char tmp[4];
        int w = 0;

        if (cons <= 0) {
            break;
        }
        w = utf8_encode_cp_local(cp_fold(cp), tmp, 4);
        if (w > 0 && usado + (size_t)w < sizeof dobra) {
            memcpy(dobra + usado, tmp, (size_t)w);
            usado += (size_t)w;
        }
        p += (size_t)cons;
    }
    dobra[usado] = '\0';
    for (i = 0; lista[i] != NULL; i++) {
        if (strcmp(dobra, lista[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Dobra uma palavra (minuscula, sem acento) em out. */
static void dobrar_palavra_local(const char *palavra, char *out,
                                 size_t out_size) {
    size_t usado = 0;
    size_t p = 0;

    out[0] = '\0';
    if (palavra == NULL || out_size == 0) {
        return;
    }
    while (palavra[p] != '\0' && usado + 1 < out_size) {
        unsigned int cp = 0;
        int cons = utf8_decode_cp(palavra + p, &cp);
        char tmp[4];
        int w = 0;

        if (cons <= 0) {
            break;
        }
        w = utf8_encode_cp_local(cp_fold(cp), tmp, 4);
        if (w > 0 && usado + (size_t)w < out_size) {
            memcpy(out + usado, tmp, (size_t)w);
            usado += (size_t)w;
        }
        p += (size_t)cons;
    }
    out[usado] = '\0';
}

/* 1 se as caudas (o que sobra de cada palavra depois do radical)
 * sao flexoes do mesmo paradigma. Pares validos (sem ordem):
 * singular/plural ("", "s"), ("a", "as"), ("o", "os"),
 * ("e", "es"); genero ("a", "o"), ("a", "e"), ("o", "e"),
 * ("os", "as"); verbo: infinitivo com as suas formas ("ar", "a"),
 * ("ar", "ando"), ("er", "e"), ("ir", "e"), ("am", "ar"),
 * ("em", "er"), ("im", "ir"), ("ado", "a"), ("ido", "e").
 * Fora da tabela: ("a", "es") — "frança" (pais, cauda "a") e
 * "francês" (adjetivo de origem, cauda "es") nao sao flexoes uma
 * da outra, mesmo com o mesmo radical "franc". */
static int caudas_compativeis(const char *a, const char *ra,
                              const char *b, const char *rb) {
    static const char *pares[][2] = {
        {"", "s"},
        {"a", "as"}, {"o", "os"}, {"e", "es"},
        {"a", "o"}, {"a", "e"}, {"o", "e"}, {"os", "as"},
        {"ar", "a"}, {"ar", "o"}, {"ar", "ando"}, {"ar", "ado"},
        {"ar", "ada"}, {"ar", "ei"}, {"ar", "ou"}, {"ar", "ava"},
        {"ar", "aria"}, {"ar", "aram"}, {"ar", "am"}, {"ar", "as"},
        {"ar", "ia"}, {"ar", "mos"}, {"ar", "des"},
        {"er", "e"}, {"er", "endo"}, {"er", "ido"}, {"er", "ida"},
        {"er", "ei"}, {"er", "ou"}, {"er", "em"}, {"er", "es"},
        {"er", "ia"}, {"er", "mos"}, {"er", "des"},
        {"ir", "i"}, {"ir", "e"}, {"ir", "indo"}, {"ir", "ido"},
        {"ir", "ida"}, {"ir", "im"}, {"ir", "is"}, {"ir", "ia"},
        {"ir", "mos"}, {"ir", "des"},
        {"am", "a"}, {"em", "e"}, {"am", "o"}, {"em", "o"},
        {"am", "ar"}, {"em", "er"}, {"im", "ir"},
        {"am", "em"}, {"am", "im"}, {"em", "im"},
        {"ando", "a"}, {"endo", "e"}, {"indo", "i"},
        {"ado", "a"}, {"ido", "e"}, {"ado", "o"}, {"ido", "o"},
        {"inho", "o"}, {"inho", "a"}, {"zinho", "o"}, {"zinho", "a"},
        {NULL, NULL}
    };
    char dobra_a[64];
    char dobra_b[64];
    const char *ta = NULL;
    const char *tb = NULL;
    size_t la = 0;
    size_t lb = 0;
    int i = 0;

    if (a == NULL || b == NULL || ra == NULL || rb == NULL) {
        return 0;
    }
    dobrar_palavra_local(a, dobra_a, sizeof dobra_a);
    dobrar_palavra_local(b, dobra_b, sizeof dobra_b);
    la = strlen(ra);
    lb = strlen(rb);
    if (strlen(dobra_a) < la || strlen(dobra_b) < lb) {
        return 0;
    }
    ta = dobra_a + la;
    tb = dobra_b + lb;
    if (strcmp(ta, tb) == 0) {
        return 1; /* mesma cauda: mesma palavra dobrada */
    }
    for (i = 0; pares[i][0] != NULL; i++) {
        if ((strcmp(ta, pares[i][0]) == 0 &&
             strcmp(tb, pares[i][1]) == 0) ||
            (strcmp(ta, pares[i][1]) == 0 &&
             strcmp(tb, pares[i][0]) == 0)) {
            return 1;
        }
    }
    return 0;
}

/* 1 se o codepoint e uma letra (a-z, A-Z ou letra acentuada latina). */
static int cp_is_letter_local(unsigned int cp) {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
        return 1;
    }
    if (cp >= 0x00C0 && cp <= 0x00FF && cp != 0x00D7 && cp != 0x00F7) {
        return 1;
    }
    return 0;
}

/* Anexa src em out sem estourar out_size (corta o resto). */
static void anexar_seguro(char *out, size_t out_size, const char *src,
                          size_t src_len) {
    size_t usado = strlen(out);

    if (usado + 1 >= out_size) {
        return;
    }
    if (usado + src_len >= out_size) {
        src_len = out_size - usado - 1;
    }
    memcpy(out + usado, src, src_len);
    out[usado + src_len] = '\0';
}

void morph_expandir_abreviacoes(const char *texto, char *out,
                                size_t out_size) {
    static const char *abrevs[][2] = {
        { "vc", "você" }, { "tb", "também" }, { "pq", "porque" },
        { "q", "que" }, { "td", "tudo" }, { "hj", "hoje" },
        { "blz", "beleza" }, { "obg", "obrigado" }, { "vlw", "valeu" },
        { "pf", "por favor" },
        { NULL, NULL }
    };
    size_t i = 0;

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';
    if (texto == NULL) {
        return;
    }
    while (texto[i] != '\0') {
        unsigned int cp = 0;
        int cons = utf8_decode_cp(texto + i, &cp);

        if (cons <= 0) {
            break;
        }
        if (cp_is_letter_local(cp)) {
            /* Palavra: junta as letras e procura no mapa. */
            size_t inicio = i;
            size_t fim = i;
            char dobra[64];
            size_t usado = 0;
            int k = 0;
            const char *expansao = NULL;

            while (texto[fim] != '\0') {
                unsigned int c2 = 0;
                int c2n = utf8_decode_cp(texto + fim, &c2);

                if (c2n <= 0 || !cp_is_letter_local(c2)) {
                    break;
                }
                fim += (size_t)c2n;
            }
            /* Dobra a palavra para a busca (minuscula, sem acento). */
            {
                size_t p = inicio;

                while (p < fim && usado + 1 < sizeof dobra) {
                    unsigned int c3 = 0;
                    int c3n = utf8_decode_cp(texto + p, &c3);
                    char tmp[4];
                    int w = 0;

                    if (c3n <= 0) {
                        break;
                    }
                    w = utf8_encode_cp_local(cp_fold(c3), tmp, 4);
                    if (w > 0 && usado + (size_t)w < sizeof dobra) {
                        memcpy(dobra + usado, tmp, (size_t)w);
                        usado += (size_t)w;
                    }
                    p += (size_t)c3n;
                }
                dobra[usado] = '\0';
            }
            for (k = 0; abrevs[k][0] != NULL; k++) {
                if (strcmp(dobra, abrevs[k][0]) == 0) {
                    expansao = abrevs[k][1];
                    break;
                }
            }
            if (expansao != NULL) {
                anexar_seguro(out, out_size, expansao, strlen(expansao));
            } else {
                anexar_seguro(out, out_size, texto + inicio, fim - inicio);
            }
            i = fim;
        } else {
            anexar_seguro(out, out_size, texto + i, (size_t)cons);
            i += (size_t)cons;
        }
    }
}
