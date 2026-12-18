/* test_memory.c - Testes da Etapa 3 (memoria).
 * Compilar: gcc -std=c11 -Wall -Wextra -I .. test_memory.c \
 *   ../memory/distributed_memory.c ../memory/episodic_memory.c \
 *   ../memory/semantic_memory.c ../memory/associative_memory.c \
 *   ../memory/consolidation.c ../memory/forgetting.c -lm
 * Rodar: ./test_memory */
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "memory/associative_memory.h"
#include "memory/consolidation.h"
#include "memory/distributed_memory.h"
#include "memory/episodic_memory.h"
#include "memory/forgetting.h"
#include "memory/semantic_memory.h"

static int passados = 0;
static int falhados = 0;

#define TEST(cond)                                                     \
    do {                                                               \
        if (cond) {                                                    \
            passados++;                                                \
        } else {                                                       \
            falhados++;                                                \
            printf("FALHOU: %s (linha %d)\n", #cond, __LINE__);       \
        }                                                              \
    } while (0)

static void testa_distmem(void) {
    DistributedMemory *dm = distmem_create();
    unsigned long n_cachorro[] = {1, 2, 3, 4, 5};
    unsigned long n_gato[] = {10, 20, 30};
    float pesos_c[] = {1.0f, 0.9f, 0.8f, 0.7f, 0.6f};
    unsigned long id_cachorro = 0;
    unsigned long id_gato = 0;
    unsigned long pista[] = {1, 2, 3};
    unsigned long pista_gato[] = {10, 20};
    unsigned long pista_vazia[] = {99, 98};
    unsigned long achado = 0;
    float score = 0.0f;
    Pattern *p = NULL;

    printf("== memoria distribuida ==\n");
    TEST(dm != NULL);
    id_cachorro = distmem_store(dm, "cachorro", n_cachorro, pesos_c, 5,
                                0.5f);
    id_gato = distmem_store(dm, "gato", n_gato, NULL, 3, 0.9f);
    TEST(id_cachorro != 0 && id_gato != 0 && id_cachorro != id_gato);
    TEST(distmem_count(dm) == 2);
    /* Pista parcial recupera o padrao certo, com o score da
     * sobreposicao (|intersecao| / |padrao|). */
    achado = distmem_recall(dm, pista, 3, &score);
    TEST(achado == id_cachorro);
    TEST(score > 0.59f && score < 0.61f); /* 3/5 = 0.6 */
    achado = distmem_recall(dm, pista_gato, 2, &score);
    TEST(achado == id_gato);
    TEST(score > 0.66f && score < 0.67f); /* 2/3 */
    /* Pista sem sobreposicao nao recupera nada. */
    achado = distmem_recall(dm, pista_vazia, 2, &score);
    TEST(achado == 0);
    TEST(score == 0.0f);
    /* Reforco aumenta importancia e usos. */
    p = distmem_find(dm, id_cachorro);
    TEST(p != NULL && p->uses == 0);
    distmem_strengthen(dm, id_cachorro, 0.2f);
    TEST(p->importance > 0.69f && p->importance < 0.71f);
    TEST(p->uses == 1);
    TEST(distmem_find(dm, 999999) == NULL);
    distmem_destroy(dm);
}

static void testa_episodica(void) {
    EpisodicMemory *em = episodic_create();
    char recentes[4][256];
    char achados[4][256];
    int n = 0;

    printf("== memoria episodica ==\n");
    TEST(em != NULL);
    TEST(episodic_add(em, "o cachorro correu no parque", 1, 0.8f) != 0);
    TEST(episodic_add(em, "o gato dormiu no sofa", 2, 0.4f) != 0);
    TEST(episodic_add(em, "o cachorro latiu para o carteiro", 3, 0.9f) != 0);
    TEST(episodic_count(em) == 3);
    /* Mais recentes primeiro. */
    n = episodic_recall_recent(em, recentes, 4);
    TEST(n == 3);
    TEST(strcmp(recentes[0], "o cachorro latiu para o carteiro") == 0);
    TEST(strcmp(recentes[1], "o gato dormiu no sofa") == 0);
    TEST(strcmp(recentes[2], "o cachorro correu no parque") == 0);
    n = episodic_recall_recent(em, recentes, 2);
    TEST(n == 2);
    TEST(strcmp(recentes[0], "o cachorro latiu para o carteiro") == 0);
    /* Busca por termo. */
    n = episodic_search(em, "parque", achados, 4);
    TEST(n == 1);
    TEST(strcmp(achados[0], "o cachorro correu no parque") == 0);
    n = episodic_search(em, "cachorro", achados, 4);
    TEST(n == 2);
    n = episodic_search(em, "elefante", achados, 4);
    TEST(n == 0);
    episodic_destroy(em);
}

static void testa_semantica(void) {
    SemanticMemory *sm = semmem_create();
    char resposta[128];
    char campo_longo[65];
    char relacao_longa[33];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int ok = 0;

    printf("== memoria semantica ==\n");
    TEST(sm != NULL);
    TEST(semmem_add_fact(sm, "cachorro", "\xC3\xA9", "animal", 0.9f) == 1);
    TEST(semmem_add_fact(sm, "gato", "\xC3\xA9", "animal", 0.8f) == 1);
    TEST(semmem_count(sm) == 2);
    /* Fato repetido nao duplica, so reforca a confianca. */
    TEST(semmem_add_fact(sm, "cachorro", "\xC3\xA9", "animal", 0.95f) == 1);
    TEST(semmem_count(sm) == 2);
    ok = semmem_query(sm, "cachorro", "\xC3\xA9", resposta,
                      sizeof(resposta));
    TEST(ok == 1);
    TEST(strcmp(resposta, "animal") == 0);
    ok = semmem_query(sm, "gato", "\xC3\xA9", resposta, sizeof(resposta));
    TEST(ok == 1);
    TEST(strcmp(resposta, "animal") == 0);
    ok = semmem_entails(sm, "cachorro", "\xC3\xA9", "animal",
                        &confianca, &profundidade);
    TEST(ok == 1 && profundidade == 1);
    TEST(confianca > 0.94f && confianca < 0.96f);
    memset(campo_longo, 'x', sizeof campo_longo - 1);
    campo_longo[sizeof campo_longo - 1] = '\0';
    memset(relacao_longa, 'r', sizeof relacao_longa - 1);
    relacao_longa[sizeof relacao_longa - 1] = '\0';
    /* Campos vazios ou maiores que a estrutura nao podem virar fatos
     * truncados, e confianca NaN/infinita nao pode contaminar a memoria. */
    TEST(semmem_add_fact(sm, "", "é", "vazio", 0.5f) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "", "objeto", 0.5f) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "é", "", 0.5f) == 0);
    TEST(semmem_add_fact(sm, campo_longo, "é", "objeto", 0.5f) == 0);
    TEST(semmem_add_fact(sm, "sujeito", relacao_longa, "objeto", 0.5f) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "é", campo_longo, 0.5f) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "é", "objeto", NAN) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "é", "objeto", INFINITY) == 0);
    TEST(semmem_add_fact(sm, "sujeito", "é", "objeto", -INFINITY) == 0);
    TEST(semmem_count(sm) == 2);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", NAN) == 0);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", INFINITY) == 0);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") > 0.94f);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", -2.0f) == 1);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") == 0.0f);
    ok = semmem_query(sm, "cachorro", "é", resposta, sizeof(resposta));
    TEST(ok == 0 && resposta[0] == '\0');
    ok = semmem_entails(sm, "cachorro", "é", "animal",
                        &confianca, &profundidade);
    TEST(ok == 0 && confianca == 0.0f && profundidade == 0);
    TEST(semmem_add_fact(sm, "cachorro", "é", "animal", 0.95f) == 1);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", 2.0f) == 1);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") == 1.0f);
    TEST(semmem_add_fact(sm, "cachorro", "é", "animal", 0.95f) == 1);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") == 1.0f);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", -0.05f) == 1);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") > 0.94f);
    TEST(semmem_add_fact(sm, "cachorro", "é", "animal", 2.0f) == 1);
    TEST(semmem_fact_confidence(sm, "cachorro", "é", "animal") == 1.0f);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", -0.05f) == 1);
    TEST(semmem_add_fact(sm, "animal", "\xC3\xA9", "um mamifero",
                         0.8f) == 1);
    /* O encadeamento reconhece artigos e compõe a confiança dos elos. */
    ok = semmem_entails(sm, "o cachorro", "são", "mamifero",
                        &confianca, &profundidade);
    TEST(ok == 1 && profundidade == 2);
    TEST(confianca > 0.75f && confianca < 0.77f);
    /* Um elo reduzido a confianca zero nao pode sustentar a inferencia. */
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", -0.95f) == 1);
    ok = semmem_entails(sm, "cachorro", "são", "mamifero",
                        &confianca, &profundidade);
    TEST(ok == 0 && confianca == 0.0f && profundidade == 0);
    TEST(semmem_reinforce_fact(sm, "cachorro", "é", "animal", 0.95f) == 1);
    ok = semmem_entails(sm, "elefante", "é", "mamifero",
                        &confianca, &profundidade);
    TEST(ok == 0 && profundidade == 0 && confianca == 0.0f);
    TEST(semmem_add_fact(sm, "gato", "ama", "cachorro", 0.9f) == 1);
    TEST(semmem_add_fact(sm, "cachorro", "ama", "animal", 0.9f) == 1);
    /* Relações arbitrárias não são tratadas como transitivas. */
    TEST(semmem_entails(sm, "gato", "ama", "animal",
                        &confianca, &profundidade) == 0);
    TEST(semmem_add_fact(sm, "livro", "de", "joao", 0.9f) == 1);
    TEST(semmem_add_fact(sm, "joao", "de", "rio", 0.8f) == 1);
    /* “de” é consultável diretamente, mas não autoriza composição. */
    ok = semmem_entails(sm, "livro", "de", "joao",
                        &confianca, &profundidade);
    TEST(ok == 1 && profundidade == 1);
    TEST(confianca > 0.89f && confianca < 0.91f);
    TEST(semmem_entails(sm, "livro", "de", "rio",
                        &confianca, &profundidade) == 0);
    TEST(semmem_entails(sm, "joao", "de", "livro",
                        &confianca, &profundidade) == 0);
    /* "faz parte de" tem semântica estrutural explicitamente transitiva. */
    TEST(semmem_add_fact(sm, "motor", "faz parte de", "carro", 0.9f) == 1);
    TEST(semmem_add_fact(sm, "carro", "faz parte de", "veículo", 0.8f) == 1);
    ok = semmem_entails(sm, "motor", "faz parte de", "veículo",
                        &confianca, &profundidade);
    TEST(ok == 1 && profundidade == 2);
    TEST(confianca > 0.71f && confianca < 0.73f);
    TEST(semmem_relation_is_transitive("faz parte de") == 1);
    TEST(semmem_relation_is_transitive("ama") == 0);
    TEST(semmem_relation_is_transitive("de") == 0);
    /* Nao sabe: devolve 0 em vez de inventar. */
    ok = semmem_query(sm, "elefante", "\xC3\xA9", resposta,
                      sizeof(resposta));
    TEST(ok == 0);
    ok = semmem_query(sm, "cachorro", "come", resposta, sizeof(resposta));
    TEST(ok == 0);
    semmem_destroy(sm);
}

static void testa_ciclo_tipo_explicito(void) {
    SemanticMemory *sm = semmem_create();

    printf("== ciclo de tipo explicito ==\n");
    TEST(sm != NULL);
    if (sm == NULL) {
        return;
    }
    /* Uma declaração explícita promove o fato Unknown sem criar duplicata. */
    TEST(semmem_add_fact(sm, "Kyoto", "é", "cidade", 0.4f) == 1);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_UNKNOWN);
    TEST(semmem_add_fact_typed(sm, "Kyoto", "é", "cidade", 0.4f,
                               SEMANTIC_ENTITY_CITY) == 1);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_CITY);
    TEST(semmem_count(sm) == 1);

    /* Reinserção desconhecida pode reforçar, mas nunca apaga o tipo. */
    TEST(semmem_add_fact(sm, "Kyoto", "é", "cidade", 0.8f) == 1);
    TEST(semmem_fact_confidence(sm, "Kyoto", "é", "cidade") == 0.8f);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_CITY);
    TEST(semmem_count(sm) == 1);

    /* Confiança zero desativa a evidência, não apaga o metadado tipado. */
    TEST(semmem_reinforce_fact(sm, "Kyoto", "é", "cidade", -2.0f) == 1);
    TEST(sm->facts[0].subject_type == SEMANTIC_ENTITY_CITY);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_UNKNOWN);
    TEST(semmem_add_fact(sm, "Kyoto", "é", "cidade", 0.2f) == 1);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_CITY);

    /* Tipo fora do enum e campos que quebrariam facts.txt não são aceitos. */
    TEST(semmem_add_fact_typed(sm, "Kyoto", "é", "cidade", 0.9f,
                               (SemanticEntityType)9) == 0);
    TEST(semmem_add_fact(sm, "sujeito|extra", "é", "cidade", 0.5f) == 0);
    TEST(semmem_add_fact_typed(sm, "sujeito", "é", "cidade\ncapital",
                               0.5f, SEMANTIC_ENTITY_CITY) == 0);
    TEST(semmem_count(sm) == 1);
    TEST(semmem_entity_type(sm, "Kyoto") == SEMANTIC_ENTITY_CITY);

    /* Tipos precisam corresponder a uma declaração afirmativa; declarações
     * positivas conflitantes tornam a consulta Unknown. */
    TEST(semmem_add_fact_typed(sm, "Lisboa", "ama", "Marta", 0.9f,
                               SEMANTIC_ENTITY_CITY) == 0);
    TEST(semmem_add_fact_typed(sm, "Roma", "é", "uma cidade", 0.9f,
                               SEMANTIC_ENTITY_CITY) == 1);
    TEST(semmem_add_fact_typed(sm, "Roma", "é", "um país", 0.9f,
                               SEMANTIC_ENTITY_COUNTRY) == 1);
    TEST(semmem_entity_type(sm, "Roma") == SEMANTIC_ENTITY_UNKNOWN);
    TEST(semmem_count(sm) == 3);
    semmem_destroy(sm);
}

static void testa_tipo_acentuado_casefold(void) {
    SemanticMemory *sm = semmem_create();
    char resposta[64];
    int ok = 0;

    printf("== tipo explicito com acentos maiusculos ==\n");
    TEST(sm != NULL);
    if (sm == NULL) {
        return;
    }

    TEST(semmem_add_fact_typed(sm, "Évora", "É", "Uma Cidade", 0.9f,
                               SEMANTIC_ENTITY_CITY) == 1);
    TEST(strcmp(sm->facts[0].subject, "Évora") == 0);
    TEST(strcmp(sm->facts[0].relation, "É") == 0);
    TEST(strcmp(sm->facts[0].object, "Uma Cidade") == 0);
    TEST(semmem_entity_type(sm, "évora") == SEMANTIC_ENTITY_CITY);
    ok = semmem_query(sm, "ÉVORA", "é", resposta, sizeof(resposta));
    TEST(ok == 1 && strcmp(resposta, "Uma Cidade") == 0);

    TEST(semmem_add_fact_typed(sm, "Índia", "É", "UM PAÍS", 0.9f,
                               SEMANTIC_ENTITY_COUNTRY) == 1);
    TEST(strcmp(sm->facts[1].subject, "Índia") == 0);
    TEST(strcmp(sm->facts[1].relation, "É") == 0);
    TEST(strcmp(sm->facts[1].object, "UM PAÍS") == 0);
    TEST(semmem_entity_type(sm, "índia") == SEMANTIC_ENTITY_COUNTRY);

    TEST(semmem_add_fact_typed(sm, "I\xCC\x81ndia", "E\xCC\x81",
                               "UM PAI\xCC\x81S", 0.95f,
                               SEMANTIC_ENTITY_COUNTRY) == 1);
    TEST(strcmp(sm->facts[2].subject, "I\xCC\x81ndia") == 0);
    TEST(strcmp(sm->facts[2].relation, "E\xCC\x81") == 0);
    TEST(strcmp(sm->facts[2].object, "UM PAI\xCC\x81S") == 0);
    TEST(semmem_entity_type(sm, "Índia") == SEMANTIC_ENTITY_COUNTRY);
    ok = semmem_query(sm, "Índia", "É", resposta, sizeof(resposta));
    TEST(ok == 1 && strcmp(resposta, "UM PAI\xCC\x81S") == 0);
    TEST(semmem_add_fact_typed(sm, "Lisboa", "é", "cidade antiga", 0.9f,
                               SEMANTIC_ENTITY_CITY) == 0);
    {
        char sujeito[64];
        char consulta_longa[65];
        char consulta_original[65];
        char sujeito_original[64];
        float confianca = 0.0f;
        unsigned int profundidade = 0;

        memset(sujeito, 'a', sizeof sujeito - 1);
        sujeito[sizeof sujeito - 1] = '\0';
        memcpy(consulta_longa, sujeito, sizeof sujeito);
        consulta_longa[sizeof sujeito - 1] = 'x';
        consulta_longa[sizeof consulta_longa - 1] = '\0';
        memcpy(consulta_original, consulta_longa, sizeof consulta_longa);
        TEST(semmem_add_fact_typed(sm, sujeito, "é", "cidade", 0.9f,
                                   SEMANTIC_ENTITY_CITY) == 1);
        memcpy(sujeito_original, sm->facts[3].subject,
               sizeof sujeito_original);
        TEST(semmem_entity_type(sm, sujeito) == SEMANTIC_ENTITY_CITY);
        TEST(semmem_entity_type(sm, consulta_longa) ==
             SEMANTIC_ENTITY_UNKNOWN);
        TEST(semmem_query(sm, consulta_longa, "é", resposta,
                          sizeof resposta) == 0);
        TEST(semmem_entails(sm, consulta_longa, "é", "cidade",
                            &confianca, &profundidade) == 0);
        TEST(semmem_entails(sm, sujeito, "é", "cidade", &confianca,
                            &profundidade) == 1);
        TEST(strcmp(consulta_longa, consulta_original) == 0);
        TEST(strcmp(sm->facts[3].subject, sujeito_original) == 0);
        TEST(strcmp(sm->facts[3].subject, sujeito) == 0);
        TEST(strcmp(sm->facts[3].relation, "é") == 0);
        TEST(strcmp(sm->facts[3].object, "cidade") == 0);
        TEST(sm->facts[3].subject_type == SEMANTIC_ENTITY_CITY);
        TEST(sm->facts[3].confidence == 0.9f);
        TEST(confianca == 0.9f && profundidade == 1);
    }
    semmem_destroy(sm);
}

static void testa_utf8_invalido_semantico(void) {
    SemanticMemory *sm = semmem_create();
    char truncado2[5] = {'X', (char)0xC3, '\0'};
    char truncado3[5] = {'Y', (char)0xE2, (char)0x82, '\0'};
    char truncado4[5] = {'Z', (char)0xF0, (char)0x9F, (char)0x98, '\0'};
    char invalido[5] = {'W', (char)0xFF, '\0'};
    char variante_case[5] = {'x', (char)0xC3, '\0'};
    char variante2[5] = {'X', (char)0xC4, '\0'};
    char variante3[5] = {'Y', (char)0xE2, (char)0x83, '\0'};
    char variante4[5] = {'Z', (char)0xF0, (char)0x9F, (char)0x99, '\0'};
    char invalido_outro[5] = {'W', (char)0xFE, '\0'};
    char valido2[6] = {'X', (char)0xC3, (char)0xA9, '\0'};
    char valido3[6] = {'Y', (char)0xE2, (char)0x82, (char)0xAC, '\0'};
    char valido4[6] = {'Z', (char)0xF0, (char)0x9F, (char)0x98,
                       (char)0x80, '\0'};
    char substituto_unicode[6] = {'W', (char)0xEF, (char)0xBF,
                                  (char)0xBD, '\0'};
    char objeto2[5] = {'O', (char)0xC3, '\0'};
    char objeto2_outro[5] = {'O', (char)0xC4, '\0'};
    char objeto2_valido[6] = {'O', (char)0xC3, (char)0xA9, '\0'};
    char objeto3[5] = {'P', (char)0xE2, (char)0x82, '\0'};
    char objeto3_outro[5] = {'P', (char)0xE2, (char)0x83, '\0'};
    char objeto3_valido[6] = {'P', (char)0xE2, (char)0x82,
                               (char)0xAC, '\0'};
    char objeto4[5] = {'Q', (char)0xF0, (char)0x9F, (char)0x98, '\0'};
    char objeto4_outro[5] = {'Q', (char)0xF0, (char)0x9F,
                             (char)0x99, '\0'};
    char objeto4_valido[6] = {'Q', (char)0xF0, (char)0x9F, (char)0x98,
                              (char)0x80, '\0'};
    char relacao_truncada[5] = {'R', (char)0xC3, '\0'};
    char relacao_outro[5] = {'R', (char)0xC4, '\0'};
    char relacao_valida[6] = {'R', (char)0xC3, (char)0xA9, '\0'};
    char objeto2_original[5];
    char objeto3_original[5];
    char objeto4_original[5];
    char relacao_original[5];
    const char *sujeitos[] = {truncado2, truncado3, truncado4, invalido};
    const char *diferentes[] = {
        variante2, valido2, variante3, valido3,
        variante4, valido4, invalido_outro, substituto_unicode
    };
    char sujeitos_originais[4][5];
    char variante_case_original[5];
    Fact fatos_originais[8];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    size_t i;

    printf("== UTF-8 invalido/truncado na memoria semantica ==\n");
    TEST(sm != NULL);
    if (sm == NULL) {
        return;
    }
    for (i = 0; i < sizeof sujeitos / sizeof sujeitos[0]; i++) {
        TEST(semmem_add_fact_typed(sm, sujeitos[i], "é", "cidade", 0.9f,
                                   SEMANTIC_ENTITY_CITY) == 1);
        memcpy(sujeitos_originais[i], sujeitos[i], sizeof sujeitos_originais[i]);
    }
    memcpy(variante_case_original, variante_case, sizeof variante_case);

    for (i = 0; i < sizeof sujeitos / sizeof sujeitos[0]; i++) {
        TEST(semmem_entity_type(sm, sujeitos[i]) == SEMANTIC_ENTITY_CITY);
        confianca = 0.0f;
        profundidade = 0;
        TEST(semmem_entails(sm, sujeitos[i], "é", "cidade", &confianca,
                            &profundidade) == 1);
        TEST(confianca == 0.9f && profundidade == 1);
    }

    /* A caixa ASCII continua sendo normalizada; o byte UTF-8 inválido segue
     * literal, sem ser decodificado nem substituído. */
    TEST(semmem_entity_type(sm, variante_case) == SEMANTIC_ENTITY_CITY);
    TEST(semmem_entails(sm, variante_case, "é", "cidade", NULL, NULL) == 1);

    for (i = 0; i < sizeof diferentes / sizeof diferentes[0]; i++) {
        TEST(semmem_entity_type(sm, diferentes[i]) ==
             SEMANTIC_ENTITY_UNKNOWN);
        TEST(semmem_entails(sm, diferentes[i], "é", "cidade", NULL,
                            NULL) == 0);
    }

    TEST(semmem_add_fact(sm, "objeto-2", "obj-rel", objeto2, 0.8f) == 1);
    TEST(semmem_add_fact(sm, "objeto-3", "obj-rel", objeto3, 0.8f) == 1);
    TEST(semmem_add_fact(sm, "objeto-4", "obj-rel", objeto4, 0.8f) == 1);
    TEST(semmem_add_fact(sm, "relacao", relacao_truncada, "alvo",
                         0.8f) == 1);
    memcpy(objeto2_original, objeto2, sizeof objeto2_original);
    memcpy(objeto3_original, objeto3, sizeof objeto3_original);
    memcpy(objeto4_original, objeto4, sizeof objeto4_original);
    memcpy(relacao_original, relacao_truncada, sizeof relacao_original);
    memcpy(fatos_originais, sm->facts, sizeof fatos_originais);

    TEST(semmem_entails(sm, "objeto-2", "obj-rel", objeto2, NULL,
                        NULL) == 1);
    TEST(semmem_entails(sm, "objeto-2", "obj-rel", objeto2_outro, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "objeto-2", "obj-rel", objeto2_valido, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "objeto-3", "obj-rel", objeto3, NULL,
                        NULL) == 1);
    TEST(semmem_entails(sm, "objeto-3", "obj-rel", objeto3_outro, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "objeto-3", "obj-rel", objeto3_valido, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "objeto-4", "obj-rel", objeto4, NULL,
                        NULL) == 1);
    TEST(semmem_entails(sm, "objeto-4", "obj-rel", objeto4_outro, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "objeto-4", "obj-rel", objeto4_valido, NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "relacao", relacao_truncada, "alvo", NULL,
                        NULL) == 1);
    TEST(semmem_entails(sm, "relacao", relacao_outro, "alvo", NULL,
                        NULL) == 0);
    TEST(semmem_entails(sm, "relacao", relacao_valida, "alvo", NULL,
                        NULL) == 0);
    TEST(semmem_relation_is_transitive(relacao_truncada) == 0);

    TEST(memcmp(variante_case, variante_case_original,
                sizeof variante_case) == 0);
    for (i = 0; i < sizeof sujeitos / sizeof sujeitos[0]; i++) {
        TEST(memcmp(sujeitos[i], sujeitos_originais[i],
                    sizeof sujeitos_originais[i]) == 0);
        TEST(memcmp(sm->facts[i].subject, fatos_originais[i].subject,
                    sizeof sm->facts[i].subject) == 0);
        TEST(memcmp(sm->facts[i].relation, fatos_originais[i].relation,
                    sizeof sm->facts[i].relation) == 0);
        TEST(memcmp(sm->facts[i].object, fatos_originais[i].object,
                    sizeof sm->facts[i].object) == 0);
        TEST(sm->facts[i].confidence == fatos_originais[i].confidence);
        TEST(sm->facts[i].subject_type == fatos_originais[i].subject_type);
    }
    TEST(memcmp(objeto2, objeto2_original, sizeof objeto2) == 0);
    TEST(memcmp(objeto3, objeto3_original, sizeof objeto3) == 0);
    TEST(memcmp(objeto4, objeto4_original, sizeof objeto4) == 0);
    TEST(memcmp(relacao_truncada, relacao_original,
                sizeof relacao_truncada) == 0);
    for (i = 4; i < 8; i++) {
        TEST(memcmp(sm->facts[i].subject, fatos_originais[i].subject,
                    sizeof sm->facts[i].subject) == 0);
        TEST(memcmp(sm->facts[i].relation, fatos_originais[i].relation,
                    sizeof sm->facts[i].relation) == 0);
        TEST(memcmp(sm->facts[i].object, fatos_originais[i].object,
                    sizeof sm->facts[i].object) == 0);
        TEST(sm->facts[i].confidence == fatos_originais[i].confidence);
        TEST(sm->facts[i].subject_type == fatos_originais[i].subject_type);
    }
    semmem_destroy(sm);
}

static void testa_associativa(void) {
    AssociativeMemory *am = assoc_create();
    unsigned long relacionados[8];
    int n = 0;

    printf("== memoria associativa ==\n");
    TEST(am != NULL);
    assoc_add(am, 1, 2, 0.8f);
    assoc_add(am, 1, 3, 0.5f);
    assoc_add(am, 2, 4, 0.6f);
    TEST(assoc_count(am) == 3);
    n = assoc_get_related(am, 1, relacionados, 8);
    TEST(n == 2);
    TEST((relacionados[0] == 2 && relacionados[1] == 3) ||
         (relacionados[0] == 3 && relacionados[1] == 2));
    /* Associacao e bidirecional. */
    n = assoc_get_related(am, 2, relacionados, 8);
    TEST(n == 2);
    TEST(assoc_strength(am, 1, 2) > 0.79f);
    TEST(assoc_strength(am, 2, 1) > 0.79f);
    TEST(assoc_strength(am, 2, 3) == 0.0f);
    TEST(assoc_strength(am, 1, 99) == 0.0f);
    /* Repetir reforca sem duplicar. */
    assoc_add(am, 1, 2, 0.3f);
    TEST(assoc_count(am) == 3);
    TEST(assoc_strength(am, 1, 2) > 0.99f); /* 0.8 + 0.3, teto 1.0 */
    assoc_destroy(am);
}

static void testa_consolidacao(void) {
    DistributedMemory *dm = distmem_create();
    EpisodicMemory *em = episodic_create();
    SemanticMemory *sm = semmem_create();
    unsigned long neuronios[] = {1, 2, 3};
    unsigned long id_padrao = 0;
    unsigned int feitos = 0;
    char resposta[128];
    int ok = 0;
    Pattern *p = NULL;

    printf("== consolidacao ==\n");
    id_padrao = distmem_store(dm, "cachorro", neuronios, NULL, 3, 0.9f);
    TEST(id_padrao != 0);
    episodic_add(em, "cachorro \xC3\xA9 animal", 10, 0.9f);
    episodic_add(em, "O ferro N\xC3\x83O \xC3\xA9 metal.", 11, 0.9f);
    episodic_add(em, "o dia estava bom", 11, 0.3f);
    feitos = consolidation_run(dm, em, sm, 100);
    /* 1 padrao importante reforçado + 1 fato criado = 2. */
    TEST(feitos == 2);
    p = distmem_find(dm, id_padrao);
    TEST(p != NULL && p->importance > 0.9f); /* foi reforçado */
    TEST(p != NULL && p->uses == 1);
    ok = semmem_query(sm, "cachorro", "\xC3\xA9", resposta,
                      sizeof(resposta));
    TEST(ok == 1);
    TEST(strcmp(resposta, "animal") == 0);
    /* O episodio sem importancia e sem " e " nao virou fato. */
    TEST(semmem_count(sm) == 1);
    TEST(semmem_fact_confidence(sm, "ferro", "\xC3\xA9", "metal") < 0.0f);
    distmem_destroy(dm);
    episodic_destroy(em);
    semmem_destroy(sm);
}

static void testa_esquecimento(void) {
    DistributedMemory *dm = distmem_create();
    unsigned long n_fraco[] = {1, 2, 3};
    unsigned long n_forte[] = {10, 20, 30, 40};
    unsigned long id_fraco = 0;
    unsigned long id_forte = 0;
    unsigned long id_protegido = 0;
    unsigned int removidos = 0;

    printf("== esquecimento ==\n");
    id_fraco = distmem_store(dm, "fraco", n_fraco, NULL, 3, 0.3f);
    id_forte = distmem_store(dm, "forte", n_forte, NULL, 4, 0.9f);
    id_protegido = distmem_store(dm, "protegido", n_fraco, NULL, 3, 0.3f);
    TEST(distmem_count(dm) == 3);
    /* Proteger eleva a importancia ao maximo. */
    forgetting_protect(dm, id_protegido);
    TEST(distmem_find(dm, id_protegido)->importance == 1.0f);
    /* Muito tempo depois, o fraco some e o importante fica. */
    removidos = forgetting_run(dm, 1000, 0.5f);
    TEST(removidos == 1);
    TEST(distmem_count(dm) == 2);
    TEST(distmem_find(dm, id_fraco) == NULL);
    TEST(distmem_find(dm, id_forte) != NULL);
    TEST(distmem_find(dm, id_protegido) != NULL);
    /* Segunda rodada nao remove mais nada (o que sobrou e protegido). */
    removidos = forgetting_run(dm, 2000, 0.5f);
    TEST(removidos == 0);
    TEST(distmem_count(dm) == 2);
    distmem_destroy(dm);
}

int main(void) {
    testa_distmem();
    testa_episodica();
    testa_semantica();
    testa_ciclo_tipo_explicito();
    testa_tipo_acentuado_casefold();
    testa_utf8_invalido_semantico();
    testa_associativa();
    testa_consolidacao();
    testa_esquecimento();
    printf("\nmemoria: %d passaram, %d falharam\n", passados, falhados);
    return falhados == 0 ? 0 : 1;
}
