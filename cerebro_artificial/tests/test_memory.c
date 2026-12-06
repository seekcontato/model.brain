/* test_memory.c - Testes da Etapa 3 (memoria).
 * Compilar: gcc -std=c11 -Wall -Wextra -I .. test_memory.c \
 *   ../memory/distributed_memory.c ../memory/episodic_memory.c \
 *   ../memory/semantic_memory.c ../memory/associative_memory.c \
 *   ../memory/consolidation.c ../memory/forgetting.c -lm
 * Rodar: ./test_memory */
#include <stdio.h>
#include <string.h>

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
    /* Nao sabe: devolve 0 em vez de inventar. */
    ok = semmem_query(sm, "elefante", "\xC3\xA9", resposta,
                      sizeof(resposta));
    TEST(ok == 0);
    ok = semmem_query(sm, "cachorro", "come", resposta, sizeof(resposta));
    TEST(ok == 0);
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
    testa_associativa();
    testa_consolidacao();
    testa_esquecimento();
    printf("\nmemoria: %d passaram, %d falharam\n", passados, falhados);
    return falhados == 0 ? 0 : 1;
}
