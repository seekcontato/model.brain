/* utf8_util.h - Decodificador pequeno para strings UTF-8 terminadas em NUL.
 * Sequencias truncadas ou invalidas consomem somente o byte inicial. */
#ifndef CEREBRO_UTF8_UTIL_H
#define CEREBRO_UTF8_UTIL_H

#include <stddef.h>
#include <string.h>

static inline int utf8_decode_cp(const char *s, unsigned int *cp)
{
    const unsigned char *bytes = (const unsigned char *)s;
    unsigned int valor;
    unsigned int minimo;
    int tamanho;
    int i;

    if (s == NULL || cp == NULL || s[0] == '\0') {
        return 0;
    }

    if (bytes[0] < 0x80) {
        *cp = bytes[0];
        return 1;
    }
    if (bytes[0] >= 0xC2 && bytes[0] <= 0xDF) {
        tamanho = 2;
        minimo = 0x80;
        valor = (unsigned int)(bytes[0] & 0x1F);
    } else if (bytes[0] >= 0xE0 && bytes[0] <= 0xEF) {
        tamanho = 3;
        minimo = 0x800;
        valor = (unsigned int)(bytes[0] & 0x0F);
    } else if (bytes[0] >= 0xF0 && bytes[0] <= 0xF4) {
        tamanho = 4;
        minimo = 0x10000;
        valor = (unsigned int)(bytes[0] & 0x07);
    } else {
        *cp = bytes[0];
        return 1;
    }

    for (i = 1; i < tamanho; i++) {
        if (bytes[i] == '\0' || (bytes[i] & 0xC0) != 0x80) {
            *cp = bytes[0];
            return 1;
        }
        valor = (valor << 6) | (unsigned int)(bytes[i] & 0x3F);
    }

    /* Rejeita formas overlong, surrogates e valores acima de U+10FFFF. */
    if (valor < minimo || (valor >= 0xD800 && valor <= 0xDFFF) ||
        valor > 0x10FFFF) {
        *cp = bytes[0];
        return 1;
    }

    *cp = valor;
    return tamanho;
}

/* Dobra ASCII e letras maiusculas do Latin-1 como codepoints completos.
 * O restante do Unicode permanece inalterado. */
static inline unsigned int utf8_simple_lower_cp(unsigned int cp)
{
    if (cp >= 'A' && cp <= 'Z') {
        return cp + ('a' - 'A');
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) ||
        (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 0x20;
    }
    return cp;
}

/* Compoe somente pares base+marca cuja letra precomposta canonica pertence
 * ao Latin-1. Nao reordena marcas nem implementa normalizacao Unicode geral. */
static inline unsigned int utf8_simple_compose_latin1(unsigned int base,
                                                       unsigned int mark)
{
    switch (mark) {
    case 0x0300: /* grave */
        if (base == 'a') return 0x00E0;
        if (base == 'e') return 0x00E8;
        if (base == 'i') return 0x00EC;
        if (base == 'o') return 0x00F2;
        if (base == 'u') return 0x00F9;
        break;
    case 0x0301: /* agudo */
        if (base == 'a') return 0x00E1;
        if (base == 'e') return 0x00E9;
        if (base == 'i') return 0x00ED;
        if (base == 'o') return 0x00F3;
        if (base == 'u') return 0x00FA;
        if (base == 'y') return 0x00FD;
        break;
    case 0x0302: /* circunflexo */
        if (base == 'a') return 0x00E2;
        if (base == 'e') return 0x00EA;
        if (base == 'i') return 0x00EE;
        if (base == 'o') return 0x00F4;
        if (base == 'u') return 0x00FB;
        break;
    case 0x0303: /* til */
        if (base == 'a') return 0x00E3;
        if (base == 'n') return 0x00F1;
        if (base == 'o') return 0x00F5;
        break;
    case 0x0308: /* trema */
        if (base == 'a') return 0x00E4;
        if (base == 'e') return 0x00EB;
        if (base == 'i') return 0x00EF;
        if (base == 'o') return 0x00F6;
        if (base == 'u') return 0x00FC;
        if (base == 'y') return 0x00FF;
        break;
    case 0x030A: /* anel */
        if (base == 'a') return 0x00E5;
        break;
    case 0x0327: /* cedilha */
        if (base == 'c') return 0x00E7;
        break;
    default:
        break;
    }
    return 0;
}

/* Lê a próxima unidade de comparação: caixa baixa + composição Latin-1
 * limitada. Bytes invalidos sao sinalizados e nunca reinterpretados. */
static inline unsigned int utf8_casefold_next_cp(const char *s,
                                                  size_t *consumed,
                                                  int *invalid_byte)
{
    unsigned int cp = 0;
    unsigned int mark = 0;
    int size;

    if (consumed != NULL) {
        *consumed = 0;
    }
    if (invalid_byte != NULL) {
        *invalid_byte = 0;
    }
    if (s == NULL || consumed == NULL || invalid_byte == NULL) {
        return 0;
    }
    size = utf8_decode_cp(s, &cp);
    if (size <= 0) {
        return 0;
    }
    if (size == 1 && (unsigned char)s[0] >= 0x80) {
        *consumed = 1;
        *invalid_byte = 1;
        return (unsigned char)s[0];
    }

    cp = utf8_simple_lower_cp(cp);
    *consumed = (size_t)size;
    if (s[size] != '\0') {
        int mark_size = utf8_decode_cp(s + size, &mark);

        if (mark_size > 0 &&
            !(mark_size == 1 && (unsigned char)s[size] >= 0x80)) {
            unsigned int composed = utf8_simple_compose_latin1(cp, mark);

            if (composed != 0) {
                cp = composed;
                *consumed += (size_t)mark_size;
            }
        }
    }
    return cp;
}

static inline int utf8_util_encode_cp(unsigned int cp, char out[4])
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* Compara sem diferenciar caixa ASCII/Latin-1 e aceita somente as
 * composicoes base+marca declaradas acima. As entradas nao sao alteradas. */
static inline int utf8_casecmp(const char *left, const char *right)
{
    if (left == NULL || right == NULL) {
        return left == right ? 0 : left == NULL ? -1 : 1;
    }
    while (*left != '\0' && *right != '\0') {
        unsigned int left_cp = 0;
        unsigned int right_cp = 0;
        size_t left_size = 0;
        size_t right_size = 0;
        int left_invalid = 0;
        int right_invalid = 0;

        left_cp = utf8_casefold_next_cp(left, &left_size, &left_invalid);
        right_cp = utf8_casefold_next_cp(right, &right_size, &right_invalid);
        if (left_size == 0 || right_size == 0) {
            break;
        }
        if (left_invalid) {
            left_cp += 0x110000u;
        }
        if (right_invalid) {
            right_cp += 0x110000u;
        }
        if (left_cp != right_cp) {
            return left_cp < right_cp ? -1 : 1;
        }
        left += left_size;
        right += right_size;
    }
    if (*left == '\0' && *right == '\0') {
        return 0;
    }
    return *left == '\0' ? -1 : 1;
}

/* Copia a chave inteira ou retorna 0 (esvaziando dst quando dst_size > 0).
 * Out_len pode ser NULL; bytes invalidos sao copiados literalmente e
 * codepoints nunca sao truncados no meio. */
static inline int utf8_casefold_copy_checked(const char *src, char *dst,
                                             size_t dst_size,
                                             size_t *out_len)
{
    size_t pos = 0;
    size_t i = 0;

    if (out_len != NULL) {
        *out_len = 0;
    }
    if (dst == NULL || dst_size == 0) {
        return 0;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return 0;
    }
    while (src[i] != '\0') {
        unsigned int cp = 0;
        size_t consumed = 0;
        int invalid_byte = 0;
        char bytes[4];
        int written = 0;

        cp = utf8_casefold_next_cp(src + i, &consumed, &invalid_byte);
        if (consumed == 0) {
            break;
        }
        if (invalid_byte) {
            bytes[0] = src[i];
            written = 1;
        } else {
            written = utf8_util_encode_cp(cp, bytes);
        }
        if (written <= 0 || (size_t)written >= dst_size - pos) {
            dst[0] = '\0';
            return 0;
        }
        memcpy(dst + pos, bytes, (size_t)written);
        pos += (size_t)written;
        i += consumed;
    }
    dst[pos] = '\0';
    if (out_len != NULL) {
        *out_len = pos;
    }
    return 1;
}

/* Compatibilidade com chamadas que precisam apenas do comprimento: 0 indica
 * entrada vazia ou falha por falta de espaço; em falha, dst fica vazio. */
static inline size_t utf8_casefold_copy(const char *src, char *dst,
                                        size_t dst_size)
{
    size_t written = 0;
    if (!utf8_casefold_copy_checked(src, dst, dst_size, &written)) {
        return 0;
    }
    return written;
}

#endif
