/* knowledge_gap.c - Lacunas de conhecimento (curiosidade funcional).
 * Implementacao conforme learning/knowledge_gap.h.
 * Em pt-BR. */
#include "learning/knowledge_gap.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAPS_CAPACIDADE_INICIAL 16

/* ---------- Utilidades de texto (mesmo criterio do dialogo) ---------- */

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8, que tem o bit alto ligado). */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Copia src para dst em minusculas (ASCII) e sem espaco nas pontas. */
static void normalizar(char *dst, size_t dst_size, const char *src)
{
    size_t inicio = 0;
    size_t fim = 0;
    size_t n = 0;
    size_t i = 0;

    if (dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return;
    }
    while (src[inicio] == ' ' || src[inicio] == '\t' ||
           src[inicio] == '\r' || src[inicio] == '\n') {
        inicio++;
    }
    fim = strlen(src);
    while (fim > inicio && (src[fim - 1] == ' ' || src[fim - 1] == '\t' ||
                            src[fim - 1] == '\r' || src[fim - 1] == '\n')) {
        fim--;
    }
    for (i = inicio; i < fim && n + 1 < dst_size; i++) {
        char c = src[i];

        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        dst[n++] = c;
    }
    dst[n] = '\0';
}

/* 1 se a palavra e uma stopword (artigo, preposicao, interrogativo,
 * verbo de ligacao ou outra palavra sem conteudo para a lacuna). */
static int eh_stopword(const char *palavra)
{
    static const char *stopwords[] = {
        "o", "a", "os", "as", "um", "uma", "uns", "umas",
        "de", "da", "do", "das", "dos", "em", "no", "na", "nos", "nas",
        "por", "pelo", "pela", "pelos", "pelas", "para", "com", "sem",
        "que", "qual", "quais", "como", "onde", "quando", "quem",
        "porque", "porquê", "quê", "quantos", "quantas",
        "quanto", "quanta", "é", "são", "ser", "esta", "está", "estão",
        "foi", "sou", "eu", "você", "ele", "ela", "me", "meu", "minha",
        "meus", "minhas", "se", "não", "sim", "e", "ou", "mas", "muito",
        "mais", "menos", "sobre", "isso", "isto", "este", "esta",
        "estes", "estas", "esse", "essa", "aquilo", "há", "tem", "têm",
        "saber", "sabe", "sabes", "diga", "diga-me", "fale",
        NULL
    };
    int i = 0;

    for (i = 0; stopwords[i] != NULL; i++) {
        if (strcmp(palavra, stopwords[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Extrai as palavras-chave de uma pergunta (palavras com conteudo,
 * sem stopwords, com ao menos 3 bytes). Devolve a quantidade. */
static int extrair_palavras_chave(const char *pergunta,
                                  char palavras[][64], int max_palavras)
{
    char copia[256];
    int total = 0;
    const char *p = NULL;

    if (pergunta == NULL) {
        return 0;
    }
    normalizar(copia, sizeof copia, pergunta);
    p = copia;
    while (*p != '\0' && total < max_palavras) {
        char buf[64];
        size_t n = 0;
        int j = 0;
        int repetida = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p) &&
               n + 1 < sizeof buf) {
            buf[n++] = *p;
            p++;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        buf[n] = '\0';
        if (n < 3 || eh_stopword(buf)) {
            continue;
        }
        for (j = 0; j < total; j++) {
            if (strcmp(palavras[j], buf) == 0) {
                repetida = 1;
                break;
            }
        }
        if (repetida) {
            continue;
        }
        snprintf(palavras[total], 64, "%s", buf);
        total++;
    }
    return total;
}

/* ---------- Criacao e destruicao ---------- */

KnowledgeGaps *gaps_create(void)
{
    KnowledgeGaps *g = calloc(1, sizeof *g);

    if (g == NULL) {
        return NULL;
    }
    g->capacity = GAPS_CAPACIDADE_INICIAL;
    g->items = calloc(g->capacity, sizeof *g->items);
    if (g->items == NULL) {
        free(g);
        return NULL;
    }
    g->count = 0;
    return g;
}

void gaps_destroy(KnowledgeGaps *g)
{
    if (g == NULL) {
        return;
    }
    free(g->items);
    free(g);
}

/* ---------- Pergunta? ---------- */

int gaps_looks_like_question(const char *text)
{
    static const char *interrogativas[] = {
        "qual", "quais", "que", "como", "onde", "quando", "quem",
        "por que", "porque", "o que", "quantos", "quantas",
        "quanto", "quanta", NULL
    };
    char copia[256];
    int i = 0;

    if (text == NULL) {
        return 0;
    }
    if (strchr(text, '?') != NULL) {
        return 1;
    }
    normalizar(copia, sizeof copia, text);
    for (i = 0; interrogativas[i] != NULL; i++) {
        size_t tam = strlen(interrogativas[i]);

        if (strncmp(copia, interrogativas[i], tam) == 0 &&
            (copia[tam] == ' ' || copia[tam] == '\0')) {
            return 1;
        }
    }
    return 0;
}

/* ---------- Registro ---------- */

int gaps_register(KnowledgeGaps *g, const char *question,
                  IntentionManager *im)
{
    char normal[128];
    char palavras[GAPS_MAX_PALAVRAS_CHAVE][64];
    int n_palavras = 0;
    unsigned int i = 0;
    KnowledgeGap *nova = NULL;

    if (g == NULL || question == NULL) {
        return 0;
    }
    if (!gaps_looks_like_question(question)) {
        return 0; /* nao e pergunta: nao vira lacuna */
    }
    normalizar(normal, sizeof normal, question);
    if (normal[0] == '\0') {
        return 0;
    }
    /* Pergunta ja registrada e ainda aberta: so conta mais uma vez. */
    for (i = 0; i < g->count; i++) {
        if (!g->items[i].resolved &&
            strcmp(g->items[i].question, normal) == 0) {
            g->items[i].times_asked++;
            return 1;
        }
    }
    if (g->count >= GAPS_MAX_TOTAL) {
        return 0; /* limite de seguranca da lista de lacunas */
    }
    if (g->count >= g->capacity) {
        unsigned int nova_capacidade = g->capacity * 2;
        KnowledgeGap *novos = realloc(g->items,
                                      nova_capacidade * sizeof *novos);
        if (novos == NULL) {
            return 0;
        }
        g->items = novos;
        g->capacity = nova_capacidade;
    }
    nova = &g->items[g->count];
    memset(nova, 0, sizeof *nova);
    snprintf(nova->question, sizeof nova->question, "%s", normal);
    n_palavras = extrair_palavras_chave(normal, palavras,
                                        GAPS_MAX_PALAVRAS_CHAVE);
    nova->keyword_count = (unsigned int)n_palavras;
    for (i = 0; i < nova->keyword_count; i++) {
        snprintf(nova->keywords[i], sizeof nova->keywords[i], "%s",
                 palavras[i]);
    }
    nova->times_asked = 1;
    nova->resolved = 0;
    nova->intention_id = 0;
    if (im != NULL) {
        char descricao[128];

        snprintf(descricao, sizeof descricao, "Aprender: %.110s", normal);
        nova->intention_id = intention_add(im, descricao, 6, 5.0f, 100,
                                           "curiosidade");
    }
    g->count++;
    return 1;
}

/* ---------- Resolucao ---------- */

int gaps_check_fact(KnowledgeGaps *g, const char *subject,
                    const char *relation, const char *object,
                    IntentionManager *im)
{
    unsigned int i = 0;
    unsigned int j = 0;
    int resolvidas = 0;

    (void)relation; /* a relacao nao decide a resolucao; sujeito/objeto sim */
    if (g == NULL || subject == NULL || object == NULL) {
        return 0;
    }
    for (i = 0; i < g->count; i++) {
        KnowledgeGap *lacuna = &g->items[i];
        int bateu = 0;

        if (lacuna->resolved) {
            continue;
        }
        for (j = 0; j < lacuna->keyword_count; j++) {
            if (strcmp(lacuna->keywords[j], subject) == 0 ||
                strcmp(lacuna->keywords[j], object) == 0) {
                bateu = 1;
                break;
            }
        }
        if (!bateu) {
            continue;
        }
        lacuna->resolved = 1;
        if (im != NULL && lacuna->intention_id != 0) {
            intention_complete(im, lacuna->intention_id);
        }
        resolvidas++;
    }
    return resolvidas;
}

/* ---------- Consultas ---------- */

unsigned int gaps_count(const KnowledgeGaps *g)
{
    if (g == NULL) {
        return 0;
    }
    return g->count;
}

unsigned int gaps_count_open(const KnowledgeGaps *g)
{
    unsigned int i = 0;
    unsigned int total = 0;

    if (g == NULL) {
        return 0;
    }
    for (i = 0; i < g->count; i++) {
        if (!g->items[i].resolved) {
            total++;
        }
    }
    return total;
}

unsigned int gaps_count_resolved(const KnowledgeGaps *g)
{
    unsigned int i = 0;
    unsigned int total = 0;

    if (g == NULL) {
        return 0;
    }
    for (i = 0; i < g->count; i++) {
        if (g->items[i].resolved) {
            total++;
        }
    }
    return total;
}

const KnowledgeGap *gaps_get(const KnowledgeGaps *g, unsigned int i)
{
    if (g == NULL || i >= g->count) {
        return NULL;
    }
    return &g->items[i];
}
