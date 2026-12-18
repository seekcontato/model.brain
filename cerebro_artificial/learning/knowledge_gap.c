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

static int pergunta_termina_com_interrogacao_unica(const char *texto)
{
    const char *p = NULL;
    const char *interrogacao = NULL;
    unsigned int quantidade = 0;

    if (texto == NULL) {
        return 0;
    }
    for (p = texto; *p != '\0'; p++) {
        if (*p == '?') {
            interrogacao = p;
            quantidade++;
        }
    }
    if (quantidade != 1 || interrogacao == NULL) {
        return 0;
    }
    for (p = interrogacao + 1; *p != '\0'; p++) {
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
            return 0;
        }
    }
    return 1;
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
        "mais", "menos", "mesmo", "sobre", "isso", "isto", "este", "esta",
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

/* Extrai palavras com conteudo, sem stopwords e com ao menos 3 bytes.
 * Retorna -1 se algum token exceder o campo e nao puder ser comparado
 * integralmente. */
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
        int token_longo = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            if (n + 1 < sizeof buf) {
                buf[n++] = *p;
            } else {
                token_longo = 1;
            }
            p++;
        }
        buf[n] = '\0';
        if (token_longo) {
            return -1;
        }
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

/* Templates deliberadamente estreitos de capital pedem uma cidade associada
 * a um contexto explicitamente Country. A forma sem artigo só aceita
 * de/do/da; a elíptica admite de/do/da/dos/das e ambas limitam o nome a uma ou
 * duas palavras. */
static SemanticEntityType tipo_esperado_da_pergunta(
    const char *question, SemanticEntityType *context_type)
{
    char normal[128];
    char tokens[16][64];
    const char *p;
    int count = 0;
    int indice_preposicao = 0;
    int inicio_pais = 0;
    int sem_artigo = 0;
    int i = 0;

    if (context_type != NULL) {
        *context_type = SEMANTIC_ENTITY_UNKNOWN;
    }
    if (question == NULL || strlen(question) >= sizeof normal) {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    normalizar(normal, sizeof normal, question);
    p = normal;
    while (*p != '\0') {
        size_t n = 0;
        int longo = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (count >= (int)(sizeof tokens / sizeof tokens[0])) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            if (n + 1 < sizeof tokens[0]) {
                tokens[count][n++] = *p;
            } else {
                longo = 1;
            }
            p++;
        }
        if (longo) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
        tokens[count][n] = '\0';
        count++;
    }
    if (count >= 3 && count <= 4 && strcmp(tokens[0], "capital") == 0 &&
        pergunta_termina_com_interrogacao_unica(question)) {
        indice_preposicao = 1;
        inicio_pais = 2;
    } else {
        if (count < 4 || strcmp(tokens[0], "qual") != 0) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
        if (count >= 6 && strcmp(tokens[1], "é") == 0 &&
            strcmp(tokens[2], "a") == 0 && strcmp(tokens[3], "capital") == 0) {
            indice_preposicao = 4;
            inicio_pais = 5;
        } else if (strcmp(tokens[1], "a") == 0 &&
                   strcmp(tokens[2], "capital") == 0) {
            indice_preposicao = 3;
            inicio_pais = 4;
        } else if (strcmp(tokens[1], "capital") == 0) {
            indice_preposicao = 2;
            inicio_pais = 3;
            sem_artigo = 1;
        } else {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
    }
    if (count - inicio_pais != 1 && count - inicio_pais != 2) {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    if (sem_artigo) {
        if (strcmp(tokens[indice_preposicao], "de") != 0 &&
            strcmp(tokens[indice_preposicao], "do") != 0 &&
            strcmp(tokens[indice_preposicao], "da") != 0) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
    } else if (strcmp(tokens[indice_preposicao], "de") != 0 &&
               strcmp(tokens[indice_preposicao], "do") != 0 &&
               strcmp(tokens[indice_preposicao], "da") != 0 &&
               strcmp(tokens[indice_preposicao], "dos") != 0 &&
               strcmp(tokens[indice_preposicao], "das") != 0) {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    for (i = inicio_pais; i < count; i++) {
        if (strlen(tokens[i]) < 3 || eh_stopword(tokens[i])) {
            return SEMANTIC_ENTITY_UNKNOWN;
        }
    }
    if (context_type != NULL) {
        *context_type = SEMANTIC_ENTITY_COUNTRY;
    }
    return SEMANTIC_ENTITY_CITY;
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
    nova->expected_type = tipo_esperado_da_pergunta(
        normal, &nova->expected_context_type);
    n_palavras = extrair_palavras_chave(normal, palavras,
                                        GAPS_MAX_PALAVRAS_CHAVE);
    if (n_palavras < 0) {
        n_palavras = 0;
    }
    nova->keyword_count = (unsigned int)n_palavras;
    for (i = 0; i < nova->keyword_count; i++) {
        /* Cada palavra-chave ocupa no maximo 63 bytes mais o NUL. */
        snprintf(nova->keywords[i], sizeof nova->keywords[i], "%.63s",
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

/* A lacuna so e coberta quando o mesmo fato contem todas as palavras-chave
 * da pergunta, na mesma ordem em que foram perguntadas. Isso evita que
 * sujeito e objeto invertidos sejam tratados como a mesma relacao. */
static int fato_cobre_lacuna(const KnowledgeGap *lacuna,
                             const char *subject, const char *object)
{
    char texto_fato[256];
    char palavras_fato[GAPS_MAX_PALAVRAS_CHAVE][64];
    int n_palavras_fato;
    unsigned int i;
    int j;
    int proxima_posicao = 0;

    if (lacuna == NULL || subject == NULL || object == NULL ||
        lacuna->keyword_count == 0) {
        return 0;
    }
    snprintf(texto_fato, sizeof texto_fato, "%.127s %.127s", subject,
             object);
    n_palavras_fato = extrair_palavras_chave(
        texto_fato, palavras_fato, GAPS_MAX_PALAVRAS_CHAVE);
    if (n_palavras_fato < 0) {
        return 0;
    }
    for (i = 0; i < lacuna->keyword_count; i++) {
        int encontrou = 0;

        for (j = proxima_posicao; j < n_palavras_fato; j++) {
            if (strcmp(lacuna->keywords[i], palavras_fato[j]) == 0) {
                encontrou = 1;
                proxima_posicao = j + 1;
                break;
            }
        }
        if (!encontrou) {
            return 0;
        }
    }
    return 1;
}

int gaps_check_fact(KnowledgeGaps *g, const char *subject,
                    const char *relation, const char *object,
                    IntentionManager *im)
{
    unsigned int i = 0;
    int resolvidas = 0;

    (void)relation; /* a cobertura usa o conteudo completo sujeito+objeto */
    if (g == NULL || subject == NULL || object == NULL) {
        return 0;
    }
    for (i = 0; i < g->count; i++) {
        KnowledgeGap *lacuna = &g->items[i];

        if (lacuna->resolved) {
            continue;
        }
        if (lacuna->expected_type != SEMANTIC_ENTITY_UNKNOWN) {
            continue;
        }
        if (!fato_cobre_lacuna(lacuna, subject, object)) {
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

int gaps_check_typed_fact_pair(KnowledgeGaps *g,
                               const char *context_subject,
                               const char *context_relation,
                               const char *context_object,
                               SemanticEntityType context_type,
                               const char *answer_subject,
                               const char *answer_relation,
                               SemanticEntityType answer_type,
                               IntentionManager *im)
{
    unsigned int i;
    int resolvidas = 0;

    if (g == NULL || context_subject == NULL || context_relation == NULL ||
        context_object == NULL || answer_subject == NULL ||
        answer_relation == NULL ||
        strcmp(context_relation, "de") != 0 ||
        strcmp(answer_relation, "é") != 0 ||
        strcmp(context_subject, answer_subject) != 0 ||
        answer_type == SEMANTIC_ENTITY_UNKNOWN) {
        return 0;
    }
    for (i = 0; i < g->count; i++) {
        KnowledgeGap *lacuna = &g->items[i];

        if (lacuna->resolved ||
            lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN ||
            lacuna->expected_type != answer_type ||
            (lacuna->expected_context_type != SEMANTIC_ENTITY_UNKNOWN &&
             lacuna->expected_context_type != context_type) ||
            !fato_cobre_lacuna(lacuna, context_subject, context_object)) {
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
