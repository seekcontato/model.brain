/* semantic_network.c - Rede semantica (Etapa 2).
 * Aprende conceitos e relacoes entre palavras. Entende frases
 * simples do tipo "X e Y" (relacao IS_A) e "X e Y" com o conectivo
 * "e" (relacao RELACIONADO). */
#include "language/semantic_network.h"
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

/* Copia src para dst em minusculas, sem cortar UTF-8 no meio. */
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
        if (pos + (size_t)written >= dst_size) {
            break;
        }
        memcpy(dst + pos, tmp, (size_t)written);
        pos += (size_t)written;
    }
    dst[pos] = '\0';
}

/* Remove pontuacao final (. , ! ? ; :) e espacos das bordas. */
static void trim_token(char *tok) {
    size_t len = strlen(tok);
    while (len > 0) {
        char c = tok[len - 1];
        if (c == ' ' || c == '.' || c == ',' || c == '!' || c == '?' ||
            c == ';' || c == ':') {
            tok[len - 1] = '\0';
            len--;
        } else {
            break;
        }
    }
}

SemanticNet *semnet_create(void) {
    SemanticNet *sn = (SemanticNet *)calloc(1, sizeof(SemanticNet));
    if (sn == NULL) {
        return NULL;
    }
    sn->concept_capacity = 64;
    sn->concepts = (Concept *)calloc(sn->concept_capacity,
                                     sizeof(Concept));
    sn->relation_capacity = 64;
    sn->relations = (Relation *)calloc(sn->relation_capacity,
                                       sizeof(Relation));
    if (sn->concepts == NULL || sn->relations == NULL) {
        free(sn->concepts);
        free(sn->relations);
        free(sn);
        return NULL;
    }
    sn->concept_count = 0;
    sn->relation_count = 0;
    sn->next_id = 1;
    return sn;
}

void semnet_destroy(SemanticNet *sn) {
    if (sn == NULL) {
        return;
    }
    free(sn->concepts);
    free(sn->relations);
    free(sn);
}

unsigned long semnet_add_concept(SemanticNet *sn, const char *name) {
    char normal[64];
    Concept *found = NULL;

    if (sn == NULL || name == NULL || name[0] == '\0') {
        return 0;
    }
    lower_copy(name, normal, sizeof(normal));
    trim_token(normal);
    if (normal[0] == '\0') {
        return 0;
    }
    found = semnet_find_concept(sn, normal);
    if (found != NULL) {
        return found->id;
    }
    if (sn->concept_count >= sn->concept_capacity) {
        unsigned int nova = sn->concept_capacity * 2;
        Concept *novo = (Concept *)realloc(sn->concepts,
                                           nova * sizeof(Concept));
        if (novo == NULL) {
            return 0;
        }
        sn->concepts = novo;
        sn->concept_capacity = nova;
    }
    sn->concepts[sn->concept_count].id = sn->next_id;
    sn->next_id++;
    snprintf(sn->concepts[sn->concept_count].name,
             sizeof(sn->concepts[sn->concept_count].name), "%s", normal);
    sn->concept_count++;
    return sn->concepts[sn->concept_count - 1].id;
}

int semnet_add_relation(SemanticNet *sn, const char *from, const char *to,
                        int type, float strength) {
    unsigned long from_id = 0;
    unsigned long to_id = 0;
    unsigned int i = 0;

    if (sn == NULL || from == NULL || to == NULL) {
        return 0;
    }
    from_id = semnet_add_concept(sn, from);
    to_id = semnet_add_concept(sn, to);
    if (from_id == 0 || to_id == 0) {
        return 0;
    }
    /* Relacao repetida: reforca a forca em vez de duplicar. */
    for (i = 0; i < sn->relation_count; i++) {
        if (sn->relations[i].from_id == from_id &&
            sn->relations[i].to_id == to_id &&
            sn->relations[i].type == type) {
            sn->relations[i].strength += 0.1f;
            if (sn->relations[i].strength > 1.0f) {
                sn->relations[i].strength = 1.0f;
            }
            return 1;
        }
    }
    if (sn->relation_count >= sn->relation_capacity) {
        unsigned int nova = sn->relation_capacity * 2;
        Relation *novo = (Relation *)realloc(sn->relations,
                                             nova * sizeof(Relation));
        if (novo == NULL) {
            return 0;
        }
        sn->relations = novo;
        sn->relation_capacity = nova;
    }
    sn->relations[sn->relation_count].from_id = from_id;
    sn->relations[sn->relation_count].to_id = to_id;
    sn->relations[sn->relation_count].type = type;
    sn->relations[sn->relation_count].strength = strength;
    if (sn->relations[sn->relation_count].strength > 1.0f) {
        sn->relations[sn->relation_count].strength = 1.0f;
    }
    if (sn->relations[sn->relation_count].strength < 0.0f) {
        sn->relations[sn->relation_count].strength = 0.0f;
    }
    sn->relation_count++;
    return 1;
}

Concept *semnet_find_concept(SemanticNet *sn, const char *name) {
    char normal[64];
    unsigned int i = 0;

    if (sn == NULL || name == NULL) {
        return NULL;
    }
    lower_copy(name, normal, sizeof(normal));
    trim_token(normal);
    for (i = 0; i < sn->concept_count; i++) {
        if (strcmp(sn->concepts[i].name, normal) == 0) {
            return &sn->concepts[i];
        }
    }
    return NULL;
}

int semnet_related(SemanticNet *sn, const char *name, char out[][64],
                   int max_out) {
    Concept *c = NULL;
    int filled = 0;
    unsigned int i = 0;
    unsigned int j = 0;

    if (sn == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    c = semnet_find_concept(sn, name);
    if (c == NULL) {
        return 0;
    }
    for (i = 0; i < sn->relation_count && filled < max_out; i++) {
        unsigned long outro = 0;
        const char *nome = NULL;
        int repetido = 0;

        if (sn->relations[i].from_id == c->id) {
            outro = sn->relations[i].to_id;
        } else if (sn->relations[i].to_id == c->id) {
            outro = sn->relations[i].from_id;
        } else {
            continue;
        }
        for (j = 0; j < sn->concept_count; j++) {
            if (sn->concepts[j].id == outro) {
                nome = sn->concepts[j].name;
                break;
            }
        }
        if (nome == NULL) {
            continue;
        }
        for (j = 0; j < (unsigned int)filled; j++) {
            if (strcmp(out[j], nome) == 0) {
                repetido = 1;
                break;
            }
        }
        if (!repetido) {
            snprintf(out[filled], 64, "%s", nome);
            filled++;
        }
    }
    return filled;
}

void semnet_learn_sentence(SemanticNet *sn, const char *sentence) {
    char copia[256];
    char *tokens[32];
    int ntok = 0;
    char *p = NULL;
    int conector = -1; /* indice do token "e" ou "e" */
    int tipo = 0;
    int i = 0;

    if (sn == NULL || sentence == NULL) {
        return;
    }
    strncpy(copia, sentence, sizeof(copia) - 1);
    copia[sizeof(copia) - 1] = '\0';
    /* Divide por espacos. */
    p = strtok(copia, " \t\r\n");
    while (p != NULL && ntok < 32) {
        trim_token(p);
        if (p[0] != '\0') {
            tokens[ntok] = p;
            ntok++;
        }
        p = strtok(NULL, " \t\r\n");
    }
    if (ntok < 3) {
        return;
    }
    for (i = 0; i < ntok; i++) {
        if (strcmp(tokens[i], "é") == 0) {
            conector = i;
            tipo = REL_IS_A;
            break;
        }
        if (strcmp(tokens[i], "e") == 0) {
            conector = i;
            tipo = REL_RELATED;
            break;
        }
    }
    if (conector <= 0 || conector >= ntok - 1) {
        return;
    }
    /* Sujeito: primeiro token; objeto: ultimo token. */
    semnet_add_relation(sn, tokens[0], tokens[ntok - 1], tipo, 0.8f);
}

unsigned int semnet_concept_count(const SemanticNet *sn) {
    if (sn == NULL) {
        return 0;
    }
    return sn->concept_count;
}

unsigned int semnet_relation_count(const SemanticNet *sn) {
    if (sn == NULL) {
        return 0;
    }
    return sn->relation_count;
}
