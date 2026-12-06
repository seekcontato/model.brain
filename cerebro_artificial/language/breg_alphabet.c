/* breg_alphabet.c - Alfabeto Breg v1.0 (Etapa 2).
 * Implementacao da codificacao de 62 IDs com entrada UTF-8.
 * Caracteres fora do alfabeto nao tem ID (-1). Maiusculas sao
 * convertidas para minusculas. */
#include "language/breg_alphabet.h"

#include <string.h>

/* Codepoint de cada ID Breg, na ordem oficial. */
static const unsigned int breg_codepoint[BREG_ALPHABET_SIZE] = {
    ' ', '\n',
    '.', ',', ';', ':', '!', '?', '\'', '"', '(', ')', '-',
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
    'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
    0x00E1, /* a agudo */
    0x00E0, /* a grave */
    0x00E2, /* a circunflexo */
    0x00E3, /* a til */
    0x00E9, /* e agudo */
    0x00EA, /* e circunflexo */
    0x00ED, /* i agudo */
    0x00F3, /* o agudo */
    0x00F4, /* o circunflexo */
    0x00F5, /* o til */
    0x00FA, /* u agudo */
    0x00FC, /* u trema */
    0x00E7  /* c cedilha */
};

/* Nomes legiveis de cada ID. */
static const char *breg_names[BREG_ALPHABET_SIZE] = {
    "espaco", "quebra de linha",
    "ponto", "virgula", "ponto e virgula", "dois pontos",
    "exclamacao", "interrogacao", "aspas simples", "aspas duplas",
    "abre parenteses", "fecha parenteses", "hifen",
    "numero 0", "numero 1", "numero 2", "numero 3", "numero 4",
    "numero 5", "numero 6", "numero 7", "numero 8", "numero 9",
    "letra a", "letra b", "letra c", "letra d", "letra e",
    "letra f", "letra g", "letra h", "letra i", "letra j",
    "letra k", "letra l", "letra m", "letra n", "letra o",
    "letra p", "letra q", "letra r", "letra s", "letra t",
    "letra u", "letra v", "letra w", "letra x", "letra y",
    "letra z",
    "a agudo", "a grave", "a circunflexo", "a til",
    "e agudo", "e circunflexo", "i agudo",
    "o agudo", "o circunflexo", "o til",
    "u agudo", "u trema", "c cedilha"
};

/* Decodifica um codepoint UTF-8 a partir de s. Devolve os bytes
 * consumidos (>= 1). Em *cp sai o codepoint (ou o byte cru se invalido). */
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

/* Escreve o codepoint cp em UTF-8 no buffer out. Devolve os bytes
 * escritos, ou -1 se nao couber. */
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

/* Converte um codepoint para sua versao minuscula (ASCII e acentos
 * do alfabeto Breg). Codepoints sem minuscula voltam iguais. */
static unsigned int cp_to_lower(unsigned int cp) {
    if (cp >= 'A' && cp <= 'Z') {
        return cp + ('a' - 'A');
    }
    switch (cp) {
        case 0x00C1: return 0x00E1; /* A agudo */
        case 0x00C0: return 0x00E0; /* A grave */
        case 0x00C2: return 0x00E2; /* A circunflexo */
        case 0x00C3: return 0x00E3; /* A til */
        case 0x00C9: return 0x00E9; /* E agudo */
        case 0x00CA: return 0x00EA; /* E circunflexo */
        case 0x00CD: return 0x00ED; /* I agudo */
        case 0x00D3: return 0x00F3; /* O agudo */
        case 0x00D4: return 0x00F4; /* O circunflexo */
        case 0x00D5: return 0x00F5; /* O til */
        case 0x00DA: return 0x00FA; /* U agudo */
        case 0x00DC: return 0x00FC; /* U trema */
        case 0x00C7: return 0x00E7; /* C cedilha */
        default: return cp;
    }
}

int breg_encode_char(const char *s, int *consumed) {
    unsigned int cp = 0;
    int n = 0;
    int i = 0;

    if (s == NULL || s[0] == '\0') {
        if (consumed != NULL) {
            *consumed = 0;
        }
        return -1;
    }
    n = utf8_decode_cp(s, &cp);
    if (consumed != NULL) {
        *consumed = n;
    }
    cp = cp_to_lower(cp);
    for (i = 0; i < BREG_ALPHABET_SIZE; i++) {
        if (breg_codepoint[i] == cp) {
            return i;
        }
    }
    return -1;
}

int breg_encode_text(const char *text, int *ids, int max_ids) {
    int count = 0;
    int pos = 0;

    if (text == NULL || ids == NULL || max_ids <= 0) {
        return 0;
    }
    while (text[pos] != '\0' && count < max_ids) {
        int consumed = 0;
        int id = breg_encode_char(text + pos, &consumed);
        if (consumed <= 0) {
            break;
        }
        pos += consumed;
        if (id >= 0) {
            ids[count] = id;
            count++;
        }
    }
    return count;
}

int breg_decode_id(int id, char *out, int out_size) {
    if (!breg_is_valid_id(id) || out == NULL || out_size <= 0) {
        return -1;
    }
    return utf8_encode_cp(breg_codepoint[id], out, out_size);
}

int breg_decode_ids(const int *ids, int n, char *out, int out_size) {
    int written = 0;
    int i = 0;

    if (ids == NULL || out == NULL || out_size <= 0) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        int bytes = breg_decode_id(ids[i], out + written,
                                   out_size - written);
        if (bytes < 0) {
            return -1;
        }
        written += bytes;
    }
    if (written < out_size) {
        out[written] = '\0';
    } else {
        return -1;
    }
    return written;
}

const char *breg_char_name(int id) {
    if (!breg_is_valid_id(id)) {
        return "invalido";
    }
    return breg_names[id];
}

int breg_is_valid_id(int id) {
    return id >= 0 && id < BREG_ALPHABET_SIZE;
}

int breg_is_vowel_id(int id) {
    if (!breg_is_valid_id(id)) {
        return 0;
    }
    /* a e i o u (23, 27, 31, 37, 43) e as vogais acentuadas 49..60. */
    if (id == 23 || id == 27 || id == 31 || id == 37 || id == 43) {
        return 1;
    }
    return id >= 49 && id <= 60;
}

int breg_is_accent_id(int id) {
    return id >= 49 && id < BREG_ALPHABET_SIZE;
}
