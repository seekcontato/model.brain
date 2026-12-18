/* test_autonomous.c - Testes do aprendizado autonomo.
 * Cobre auto_learn_text, auto_learn_file, auto_learn_folder,
 * lacunas de conhecimento (curiosidade) e limites de seguranca.
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "cognition/intention.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "learning/autonomous_learning.h"
#include "learning/knowledge_gap.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"

static unsigned int testes_passaram = 0;
static unsigned int testes_total = 0;

/* Registra um teste: conta como passado se a condicao for verdadeira. */
#define TESTE(cond) do { \
    testes_total++; \
    if (cond) { \
        testes_passaram++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); \
    } \
} while (0)

/* Monta um caminho de teste: $TMPDIR/<nome> quando existir, senao
 * ./<nome> no diretorio atual (o /tmp pode nao existir no Termux). */
static void caminho_teste(char *dst, size_t dst_size, const char *nome)
{
    const char *tmp = getenv("TMPDIR");

    if (tmp != NULL && tmp[0] != '\0') {
        snprintf(dst, dst_size, "%s/%s", tmp, nome);
    } else {
        snprintf(dst, dst_size, "./%s", nome);
    }
}

/* Escreve um arquivo de teste com o conteudo dado. Devolve 1 se ok. */
static int escrever_arquivo(const char *caminho, const char *conteudo)
{
    FILE *f = fopen(caminho, "w");

    if (f == NULL) {
        return 0;
    }
    fputs(conteudo, f);
    fclose(f);
    return 1;
}

/* ---------- Ler texto: fatos, lexico, episodios, associacoes ---------- */

static void teste_ler_texto_fatos(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    AutoLearnStats tipos_stats;
    char resposta[1024];
    char objeto[64];
    const char *texto =
        "A capital da França é Paris.\n"
        "O café é uma bebida.\n"
        "A lua é um satélite.\n"
        "Os pássaros são animais.\n";
    const char *declaracoes_tipos =
        "França é um país.\n"
        "Paris é uma cidade.\n";

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, texto, &stats) == 1);
    TESTE(stats.frases_validas == 4);
    TESTE(stats.fatos_novos >= 5);
    TESTE(stats.palavras_novas >= 5);
    TESTE(stats.episodios_novos >= 4);
    /* Fatos "X é Y" na memoria semantica. */
    TESTE(semmem_query(b->semmem, "capital", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "paris") == 0);
    TESTE(semmem_query(b->semmem, "café", "é", objeto,
                       (int)sizeof objeto) == 1);
    /* Objeto e a frase completa depois do conector (1.2.0): "uma
     * bebida", nao so "bebida". */
    TESTE(strcmp(objeto, "uma bebida") == 0);
    TESTE(semmem_query(b->semmem, "lua", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "um satélite") == 0);
    /* Fato "X são Y". */
    TESTE(semmem_query(b->semmem, "pássaros", "são", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "animais") == 0);
    /* Fato "X de Y" extraido de "A capital da França é Paris". */
    TESTE(semmem_query(b->semmem, "capital", "de", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "frança") == 0);
    /* Palavras novas entraram no lexico. */
    TESTE(lexicon_contains(b->lexicon, "paris") == 1);
    TESTE(lexicon_contains(b->lexicon, "frança") == 1);
    TESTE(lexicon_contains(b->lexicon, "pássaros") == 1);
    TESTE(lexicon_contains(b->lexicon, "satélite") == 1);
    /* Episodios e associacoes do texto. */
    TESTE(episodic_count(b->episodic) >= 4);
    TESTE(assoc_count(b->assoc) >= 1);
    /* As respostas comuns continuam sendo verificadas antes de ensinar
     * as frases de tipo, que não devem contaminar a geração genérica. */
    TESTE(brain_respond(b, "o que são os pássaros?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "animais") != NULL);
    TESTE(brain_respond(b, "o que é o café?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "bebida") != NULL);
    auto_stats_init(&tipos_stats);
    TESTE(auto_learn_text(b, declaracoes_tipos, &tipos_stats) == 1);
    TESTE(tipos_stats.frases_validas == 2);
    TESTE(semmem_entity_type(b->semmem, "França") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(b->semmem, "Paris") == SEMANTIC_ENTITY_CITY);
    /* Com tipos explícitos, a consulta estrita de capital usa a cidade. */
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "Paris") != NULL ||
          strstr(resposta, "paris") != NULL);
    brain_destroy(b);
}

/* ---------- Relação faz-parte-de: extração, aprendizado e inferência ----- */

static void teste_inferencia_parte_de(void)
{
    Brain *b = brain_create("Teste");
    AutoFato fatos[2];
    AutoLearnStats stats;
    char resposta[1024];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int n = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    n = auto_extrair_fatos("O motor faz parte do carro.", fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "motor") == 0);
        TESTE(strcmp(fatos[0].relation, "faz parte de") == 0);
        TESTE(strcmp(fatos[0].object, "carro") == 0);
    }
    TESTE(auto_extrair_fatos("O ferro NÃO é metal.", fatos, 2) == 0);
    TESTE(auto_extrair_fatos("O ferro nao é metal.", fatos, 2) == 0);
    n = auto_extrair_fatos("O ferro é metal.", fatos, 2);
    TESTE(n == 1 && strcmp(fatos[0].object, "metal") == 0);
    n = auto_extrair_fatos("A capital do Japão é Tóquio.", fatos, 2);
    TESTE(n == 2);
    if (n == 2) {
        TESTE(strcmp(fatos[0].relation, "é") == 0 &&
              strcmp(fatos[0].object, "tóquio") == 0);
        TESTE(strcmp(fatos[1].subject, "capital") == 0 &&
              strcmp(fatos[1].relation, "de") == 0 &&
              strcmp(fatos[1].object, "japão") == 0);
    }
    n = auto_extrair_fatos("A capital do Japão é antiga.", fatos, 2);
    TESTE(n == 2);
    if (n == 2) {
        TESTE(strcmp(fatos[0].relation, "é") == 0 &&
              strcmp(fatos[0].object, "antiga") == 0);
        TESTE(strcmp(fatos[1].subject, "capital") == 0 &&
              strcmp(fatos[1].relation, "de") == 0 &&
              strcmp(fatos[1].object, "japão") == 0);
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(
              b, "O motor faz parte do carro. O carro faz parte do veículo.",
              &stats) == 1);
    TESTE(stats.frases_validas == 2);
    TESTE(semmem_entails(b->semmem, "motor", "faz parte de", "veículo",
                         &confianca, &profundidade) == 1);
    TESTE(profundidade == 2);
    TESTE(brain_respond(b, "o motor faz parte do veículo?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "2 elos") != NULL);
    TESTE(brain_respond(b, "o motor é veículo?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL);
    brain_destroy(b);
}

static void teste_alias_sigla_exige_afirmacao_estrita(void)
{
    static const char *declaracoes[] = {
        "EUA não é sigla de Estados Unidos.",
        "EUA é sigla de Estados Unidos?"
    };
    const char *pergunta = "qual a capital dos EUA?";
    int i = 0;

    for (i = 0; i < 2; i++) {
        Brain *b = brain_create("Teste de alias explícito");
        AutoFato fatos[2];
        AutoLearnStats stats;
        char resposta[1024];
        int n = 0;

        TESTE(b != NULL);
        if (b == NULL) {
            continue;
        }
        auto_stats_init(&stats);
        TESTE(auto_learn_text(
                  b,
                  "Estados Unidos é um país. Washington é uma cidade. "
                  "A capital dos Estados Unidos é Washington.",
                  &stats) == 1);
        TESTE(semmem_entity_type(b->semmem, "Estados Unidos") ==
              SEMANTIC_ENTITY_COUNTRY);
        TESTE(brain_respond(b, "qual a capital dos Estados Unidos?",
                            resposta, sizeof resposta) == 1);

        n = auto_extrair_fatos(declaracoes[i], fatos, 2);
        if (i == 0) {
            TESTE(n == 0);
        } else {
            TESTE(n == 1);
            if (n == 1) {
                TESTE(strcmp(fatos[0].relation,
                             SEMANTIC_RELATION_COUNTRY_ALIAS) != 0);
            }
        }

        auto_stats_init(&stats);
        TESTE(auto_learn_text(b, declaracoes[i], &stats) == 1);
        TESTE(semmem_fact_confidence(
                  b->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
                  "estados unidos") < 0.0f);
        TESTE(brain_respond(b, pergunta, resposta, sizeof resposta) == 0);
        TESTE(strstr(resposta, "declaração explícita") != NULL);
        brain_destroy(b);
    }
}

/* ---------- Lixo e ignorado: linhas vazias, numeros, palavra solta --- */

static void teste_lixo_ignorado(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    const char *texto =
        "\n"
        "   \n"
        "12345\n"
        "...\n"
        "!!!\n"
        "Olá.\n"
        "O sol é estrela.\n";

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, texto, &stats) == 1);
    TESTE(stats.frases_lidas == 3);
    TESTE(stats.frases_validas == 1);
    TESTE(stats.fatos_novos == 1);
    TESTE(lexicon_contains(b->lexicon, "sol") == 1);
    TESTE(lexicon_contains(b->lexicon, "estrela") == 1);
    /* A palavra solta "Olá" nao entrou no lexico: foi ignorada. */
    TESTE(lexicon_contains(b->lexicon, "olá") == 0);
    brain_destroy(b);
}

/* ---------- Curiosidade: lacuna registrada e resolvida ---------- */

static void teste_lacuna(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char resposta[1024];

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    /* Contexto e candidato precisam de tipos explícitos para a lacuna. */
    brain_learn_text(b, "França é um país.", 1);
    brain_learn_text(b, "Paris é uma cidade.", 1);
    /* Nao sabe: vira lacuna (com intencao de aprendizado). */
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(gaps_count(b->gaps) == 1);
    TESTE(gaps_get(b->gaps, 0) != NULL);
    TESTE(gaps_get(b->gaps, 0)->times_asked == 1);
    TESTE(gaps_get(b->gaps, 0)->resolved == 0);
    TESTE(gaps_get(b->gaps, 0)->intention_id != 0);
    TESTE(intention_count_active(b->intentions) >= 1);
    /* Perguntar de novo: conta mais uma vez, sem duplicar a lacuna. */
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 0);
    TESTE(gaps_count(b->gaps) == 1);
    TESTE(gaps_get(b->gaps, 0)->times_asked == 2);
    /* "olá" e saudacao (respondida) e nao e pergunta: nao vira lacuna. */
    TESTE(brain_respond(b, "olá", resposta, sizeof resposta) == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    TESTE(gaps_count(b->gaps) == 1);
    /* Ler o texto com a resposta resolve a lacuna. */
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A capital da França é Paris.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    TESTE(gaps_get(b->gaps, 0)->resolved == 1);
    TESTE(intention_count_active(b->intentions) == 0);
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "Paris") != NULL ||
          strstr(resposta, "paris") != NULL);
    /* Mesmo fluxo via /aprender: fato ensinado + lacuna resolvida. */
    TESTE(brain_respond(b, "o que é o ferro?", resposta,
                        sizeof resposta) == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    brain_learn_text(b, "O ferro é metal.", 1);
    TESTE(auto_check_gaps_for_text(b, "O ferro é metal.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    TESTE(brain_respond(b, "o que é o ferro?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "metal") != NULL);
    brain_destroy(b);
}

/* ---------- Tipo explícito da resposta em perguntas sobre capitais ---------- */

static void teste_lacuna_tipo_resposta_cidade(void)
{
    Brain *b = brain_create("Teste");
    KnowledgeGaps *g = gaps_create();
    const KnowledgeGap *lacuna;

    TESTE(b != NULL && g != NULL);
    if (b == NULL || g == NULL) {
        brain_destroy(b);
        gaps_destroy(g);
        return;
    }
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    brain_learn_text(b, "Japão é um país.", 1);
    TESTE(semmem_entity_type(b->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(auto_register_gap(b, "qual é a capital do Japão?") == 1);
    lacuna = gaps_get(b->gaps, 0);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY);
    TESTE(lacuna != NULL &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);

    /* A mesma frase dá contexto, mas antiga não tem tipo conhecido. */
    TESTE(auto_check_gaps_for_text(b,
              "A capital do Japão é antiga.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);

    /* Fatos de frases diferentes não podem combinar artificialmente. */
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é antiga. Tóquio é uma cidade.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Osaka.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);

    /* O candidato explicitamente tipado fecha quando vem com o contexto. */
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Tóquio.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);

    /* A forma curta mantém o mesmo tipo esperado e o mesmo filtro factual. */
    TESTE(auto_register_gap(b, "qual a capital do Japão?") == 1);
    lacuna = gaps_get(b->gaps, 1);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY);
    TESTE(lacuna != NULL &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é antiga.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Tóquio.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);

    /* A forma exata sem artigo mantém City esperado e Country no contexto. */
    TESTE(auto_register_gap(b, "qual capital do Japão?") == 1);
    lacuna = gaps_get(b->gaps, 2);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY);
    TESTE(lacuna != NULL &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é antiga.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Tóquio.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);

    /* Um contexto sem tipo Country não fecha; a declaração explícita
     * permite resolver depois sem inferir pelo nome desconhecido. */
    TESTE(auto_register_gap(b, "qual é a capital de Zelvar?") == 1);
    lacuna = gaps_get(b->gaps, 3);
    TESTE(lacuna != NULL &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(auto_check_gaps_for_text(
              b, "A capital de Zelvar é Tóquio.") == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    brain_learn_text(b, "Zelvar é um país.", 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital de Zelvar é Tóquio.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);

    /* Variações fora do template estrito não recebem tipo por heurística. */
    TESTE(gaps_register(g, "qual é a capital japonesa?", NULL) == 1);
    lacuna = gaps_get(g, 0);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(gaps_register(g, "qual é a capital do Japão para você?", NULL) == 1);
    lacuna = gaps_get(g, 1);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(gaps_register(g, "qual capital do Japão?", NULL) == 1);
    lacuna = gaps_get(g, 2);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(gaps_register(g, "qual a capital japonesa?", NULL) == 1);
    lacuna = gaps_get(g, 3);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(gaps_register(g, "qual é capital do Japão?", NULL) == 1);
    lacuna = gaps_get(g, 4);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(gaps_register(g, "qual capital da França?", NULL) == 1);
    lacuna = gaps_get(g, 5);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(gaps_register(g, "qual capital de Portugal?", NULL) == 1);
    lacuna = gaps_get(g, 6);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    TESTE(gaps_register(g, "qual capital do Japão para você?", NULL) == 1);
    lacuna = gaps_get(g, 7);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(gaps_register(g, "qual capital dos Estados Unidos?", NULL) == 1);
    lacuna = gaps_get(g, 8);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN);
    gaps_destroy(g);
    brain_destroy(b);
}

static void teste_tipo_exige_declaracao_positiva_explicita(void)
{
    Brain *b = brain_create("Teste de tipos");
    AutoFato fatos[2];
    AutoLearnStats stats;
    unsigned int fatos_antes = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }

    /* Pergunta não é declaração e não fornece fato para fechamento de lacuna. */
    TESTE(auto_extrair_fatos("Tóquio é uma cidade?", fatos, 2) == 1);
    TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "Tóquio é uma cidade?", 1);
    TESTE(semmem_entity_type(b->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "Paris é uma cidade?", &stats) == 1);
    TESTE(semmem_entity_type(b->semmem, "Paris") ==
          SEMANTIC_ENTITY_UNKNOWN);

    /* O primeiro token não pode receber o tipo de um sujeito composto. */
    brain_learn_text(b, "Dizem que Paris é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "dizem") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "Paris") ==
          SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "A capital de Roma é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "capital") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "Roma") ==
          SEMANTIC_ENTITY_UNKNOWN);

    /* Contexto de capital, negação e formas não exatas não criam tipo. */
    brain_learn_text(b, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(b, "Tóquio não é uma cidade.", 1);
    brain_learn_text(b, "Tóquio é uma cidade antiga.", 1);
    brain_learn_text(b, "Tóquio era uma cidade.", 1);
    brain_learn_text(b, "PARIS é antiga.", 1);
    TESTE(semmem_entity_type(b->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "Paris") ==
          SEMANTIC_ENTITY_UNKNOWN);

    /* Só a declaração explícita exata atribui o tipo. */
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "tóquio") == SEMANTIC_ENTITY_CITY);
    fatos_antes = semmem_count(b->semmem);
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    TESTE(semmem_count(b->semmem) == fatos_antes);
    TESTE(semmem_entity_type(b->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);
    brain_learn_text(b, "Tóquio não é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);

    /* Declarações positivas de tipos diferentes tornam a consulta ambígua. */
    brain_learn_text(b, "Roma é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "Roma") == SEMANTIC_ENTITY_CITY);
    brain_learn_text(b, "Roma é um país.", 1);
    TESTE(semmem_entity_type(b->semmem, "Roma") ==
          SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "Brasil é um país.", 1);
    TESTE(semmem_entity_type(b->semmem, "Brasil") ==
          SEMANTIC_ENTITY_COUNTRY);

    /* Mesmo com candidato já tipado, pergunta contextual não fecha lacuna. */
    brain_learn_text(b, "Japão é um país.", 1);
    TESTE(auto_register_gap(b, "qual é a capital do Japão?") == 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Tóquio?") == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(auto_check_gaps_for_text(
              b, "A capital do Japão é Tóquio.") == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    brain_destroy(b);
}

static void teste_tipo_explicito_sujeito_de_composto(void)
{
    Brain *b = brain_create("Teste de sujeito composto");
    AutoFato fatos[2];
    int n = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }

    n = auto_extrair_fatos("Rio de Janeiro é uma cidade.", fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "rio de janeiro") == 0);
        TESTE(strcmp(fatos[0].relation, "é") == 0);
        TESTE(strcmp(fatos[0].object, "uma cidade") == 0);
        TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_CITY);
    }
    brain_learn_text(b, "Rio de Janeiro é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "rio de janeiro") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(b->semmem, "rio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "janeiro") ==
          SEMANTIC_ENTITY_UNKNOWN);
    /* Nem o extrator genérico nem o de relações podem promover os segmentos. */
    TESTE(semmem_fact_confidence(b->semmem, "rio", "é", "uma cidade") <
          0.0f);
    TESTE(semmem_fact_confidence(b->semmem, "rio", "de", "janeiro") <
          0.0f);

    /* O padrão é estrutural, não uma lista de nomes conhecidos. */
    brain_learn_text(b, "Zelvar de Qunor é antiga.", 1);
    TESTE(semmem_entity_type(b->semmem, "zelvar de qunor") ==
          SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "Zelvar de Qunor é um país.", 1);
    TESTE(semmem_entity_type(b->semmem, "zelvar de qunor") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(b->semmem, "zelvar") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "qunor") ==
          SEMANTIC_ENTITY_UNKNOWN);

    /* Perguntas, cláusulas e sintagmas com artigo continuam conservadores. */
    n = auto_extrair_fatos("Rio de Janeiro é uma cidade?", fatos, 2);
    TESTE(n == 1 &&
          strcmp(fatos[0].subject, "rio de janeiro") == 0 &&
          fatos[0].subject_type == SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "Dizem que Paris é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "dizem") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "paris") ==
          SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(b, "A capital de Roma é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "capital") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "capital de roma") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b->semmem, "roma") ==
          SEMANTIC_ENTITY_UNKNOWN);

    /* Declaração de capital mantém a relação de contexto preexistente. */
    brain_learn_text(b, "A capital da França é Paris.", 1);
    TESTE(semmem_fact_confidence(b->semmem, "capital", "de", "frança") >=
          0.0f);
    brain_destroy(b);
}

static void teste_tipo_explicito_sujeito_bare_dois_tokens(void)
{
    Brain *direto = brain_create("Dois tokens diretos");
    Brain *indireto = brain_create("Dois tokens indiretos");
    Brain *com_artigo = brain_create("Dois tokens com artigo");
    AutoFato fatos[2];
    int n = 0;

    TESTE(direto != NULL && indireto != NULL && com_artigo != NULL);
    if (direto == NULL || indireto == NULL || com_artigo == NULL) {
        goto limpeza;
    }

    n = auto_extrair_fatos("Buenos Aires é uma cidade.", fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "buenos aires") == 0);
        TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_CITY);
    }
    brain_learn_text(direto, "Buenos Aires é uma cidade.", 1);
    TESTE(semmem_entity_type(direto->semmem, "Buenos Aires") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(direto->semmem, "Buenos") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(direto->semmem, "Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);

    brain_learn_text(indireto,
                     "Dizem que Buenos Aires é uma cidade.", 1);
    brain_learn_text(indireto, "Zelvar Quanor é antiga.", 1);
    TESTE(semmem_entity_type(indireto->semmem, "Buenos Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(indireto->semmem, "Buenos") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(indireto->semmem, "Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(indireto->semmem, "Zelvar Quanor") ==
          SEMANTIC_ENTITY_UNKNOWN);

    brain_learn_text(com_artigo, "O Buenos Aires é uma cidade.", 1);
    brain_learn_text(com_artigo, "O Rio de Janeiro é uma cidade.", 1);
    TESTE(semmem_entity_type(com_artigo->semmem, "Buenos Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(com_artigo->semmem, "Rio de Janeiro") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(com_artigo->semmem, "Rio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(com_artigo->semmem, "Janeiro") ==
          SEMANTIC_ENTITY_UNKNOWN);

limpeza:
    brain_destroy(direto);
    brain_destroy(indireto);
    brain_destroy(com_artigo);
}

static void teste_caixa_utf8_declaracoes_tipadas(void)
{
    Brain *b = brain_create("Teste de caixa UTF-8");
    AutoFato fatos[2];
    char objeto[64];
    int n = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }

    /* Reproduz o conector É maiúsculo e conserva os bytes do fato. */
    n = auto_extrair_fatos("Évora É uma cidade.", fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "Évora") == 0);
        TESTE(strcmp(fatos[0].relation, "É") == 0);
        TESTE(strcmp(fatos[0].object, "uma cidade") == 0);
        TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_CITY);
    }
    brain_learn_text(b, "Évora É uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "évora") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_query(b->semmem, "évora", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "uma cidade") == 0);
    TESTE(b->semmem->count == 1);
    if (b->semmem->count == 1) {
        TESTE(strcmp(b->semmem->facts[0].subject, "Évora") == 0);
        TESTE(strcmp(b->semmem->facts[0].relation, "É") == 0);
        TESTE(strcmp(b->semmem->facts[0].object, "uma cidade") == 0);
    }

    /* Á/Í em nomes e Í no rótulo são comparados como codepoints completos. */
    brain_learn_text(b, "Ávila é uma cidade.", 1);
    TESTE(semmem_entity_type(b->semmem, "ávila") ==
          SEMANTIC_ENTITY_CITY);
    brain_learn_text(b, "Índia é um PAÍS.", 1);
    TESTE(semmem_entity_type(b->semmem, "índia") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_query(b->semmem, "índia", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "um paÍs") == 0);
    brain_destroy(b);
}

static void teste_declaracoes_tipadas_nfd_limitado(void)
{
    Brain *b = brain_create("Teste NFC/NFD limitado");
    AutoFato fatos[2];
    AutoLearnStats stats;
    char objeto[64];
    int n = 0;
    const char *texto =
        "e\xCC\x81vora e\xCC\x81 uma cidade. "
        "i\xCC\x81ndia e\xCC\x81 um pai\xCC\x81s.";

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }

    n = auto_extrair_fatos("e\xCC\x81vora e\xCC\x81 uma cidade.",
                          fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "e\xCC\x81vora") == 0);
        TESTE(strcmp(fatos[0].relation, "e\xCC\x81") == 0);
        TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_CITY);
    }

    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, texto, &stats) == 1);
    TESTE(stats.frases_validas == 2);
    TESTE(semmem_entity_type(b->semmem, "Évora") == SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(b->semmem, "Índia") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_query(b->semmem, "ÉVORA", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "uma cidade") == 0);
    TESTE(semmem_query(b->semmem, "Índia", "É", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "um pai\xCC\x81s") == 0);

    TESTE(b->semmem->count == 2);
    if (b->semmem->count == 2) {
        TESTE(strcmp(b->semmem->facts[0].subject, "e\xCC\x81vora") == 0);
        TESTE(strcmp(b->semmem->facts[0].relation, "e\xCC\x81") == 0);
        TESTE(strcmp(b->semmem->facts[1].subject, "i\xCC\x81ndia") == 0);
        TESTE(strcmp(b->semmem->facts[1].relation, "e\xCC\x81") == 0);
        TESTE(strcmp(b->semmem->facts[1].object,
                     "um pai\xCC\x81s") == 0);
    }
    brain_destroy(b);
}

/* ---------- Uma palavra compartilhada nao resolve outra lacuna ---------- */

static void teste_lacuna_nao_fecha_por_palavra_compartilhada(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char resposta[1024];

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Japão é um país.", 1);
    TESTE(brain_respond(b, "qual é a capital do japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A capital da França é Paris.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    TESTE(brain_respond(b, "qual é a capital do japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A capital do Japão é Tóquio.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    TESTE(brain_respond(b, "qual é a capital do japão?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "tóquio") != NULL ||
          strstr(resposta, "Tóquio") != NULL);
    brain_destroy(b);
}

/* ---------- Ordem da relacao e polaridade no fechamento de lacunas ----- */

static void teste_lacuna_rejeita_relacao_invertida(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Japão é um país.", 1);
    TESTE(auto_register_gap(b, "qual é a capital do japão?") == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O Japão é uma capital.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A capital do Japão é Tóquio.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    brain_destroy(b);
}

static void teste_lacuna_nao_fecha_com_fato_negativo(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    TESTE(auto_register_gap(b, "o que é o ferro?") == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O ferro não é metal.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O ferro é metal.", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 1);
    TESTE(auto_gaps_abertas(b) == 0);
    brain_destroy(b);

    b = brain_create("Teste");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Japão é um país.", 1);
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    TESTE(auto_register_gap(b, "qual é a capital do japão?") == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A capital do Japão NÃO é Tóquio.",
                          &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 0);
    TESTE(auto_gaps_abertas(b) == 1);
    brain_destroy(b);
}

static void teste_limites_filtro_polaridade(void)
{
    static const char *negativas[] = {
        "O ferro NÃO é metal.",
        "O ferro NUNCA é metal.",
        "O ferro jamais é metal.",
        "Nenhum metal é líquido.",
        "Nenhuma substância é metal.",
        "NENHUNS metais são líquidos.",
        "NENHUMAS substâncias são líquidas.",
        "NINGUÉM é metal.",
        "O ferro tampouco é metal.",
        "O ferro, de modo algum, é metal.",
        "O ferro, de forma alguma, é metal.",
        "O ferro, de maneira alguma, é metal.",
        "O ferro, de jeito algum, é metal.",
        "O ferro, em hipótese alguma, é metal.",
        "O ferro, sob hipótese alguma, é metal."
    };
    AutoFato fatos[2];
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char objeto[64];
    char nfd_nao[] = "O ferro na\xcc\x83o é metal.";
    char nfd_ninguem[] = "NINGUE\xcc\x81M é metal.";
    char utf8_truncada[] = {
        'O', ' ', 'n', 'a', 'o', (char)0xe2, (char)0x80, '\0'
    };
    char combinante_truncada[] = {
        'n', 'a', 'o', (char)0xcc, '\0'
    };
    char token_longo[256];
    char texto_longo[2048];
    int i = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    for (i = 0; i < (int)(sizeof negativas / sizeof negativas[0]); i++) {
        TESTE(auto_frase_contem_negacao(negativas[i]) == 1);
        TESTE(auto_extrair_fatos(negativas[i], fatos, 2) == 0);
    }

    /* Marcadores são tokens, não substrings: "semestre" é afirmativo. */
    TESTE(auto_frase_contem_negacao("O semestre é longo.") == 0);
    TESTE(auto_extrair_fatos("O semestre é longo.", fatos, 2) == 1);
    TESTE(auto_extrair_fatos("O ferro é metal.", fatos, 2) == 1);

    /* Caixa acentuada composta/decomposta e pontuação UTF-8 adjacente. */
    TESTE(auto_frase_contem_negacao(nfd_nao) == 1);
    TESTE(auto_frase_contem_negacao(nfd_ninguem) == 1);
    TESTE(auto_frase_contem_negacao("O ferro ‘não’ é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro “não” é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro—não—é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro não é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro «não» é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro，não，é metal。") == 1);
    TESTE(auto_frase_contem_negacao(
              "O ferro\xe2\x80\x8b" "não" "\xe2\x80\x8b" "é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro\xc2\x85" "não é metal.") == 1);
    TESTE(auto_frase_contem_negacao(
              "O ferro\xe1\x9a\x80" "não" "\xe1\x9a\x80" "é metal.") ==
          1);
    TESTE(auto_frase_contem_negacao("O ferro‚não‚é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro‛não‛é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro„não‟é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro‹não›é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro․não․é metal.") == 1);
    TESTE(auto_frase_contem_negacao("O ferro‥não‥é metal.") == 1);
    /* U+2060 é word joiner, não um espaço: não é removido como delimitador. */
    TESTE(auto_frase_contem_negacao("O ferro⁠não⁠é metal.") == 0);
    TESTE(auto_frase_contem_negacao("O ferro (não), é metal.") == 1);
    TESTE(auto_frase_contem_negacao(NULL) == 0);
    TESTE(auto_frase_contem_negacao("") == 0);

    /* UTF-8 incompleto não deve ler além do NUL nem virar um marcador. */
    TESTE(auto_frase_contem_negacao(utf8_truncada) == 0);
    TESTE(auto_frase_contem_negacao(combinante_truncada) == 0);

    /* Palavra longa não é truncada para coincidir com "nao"; texto longo
     * continua sendo percorrido até encontrar um marcador posterior. */
    memset(token_longo, 'x', sizeof token_longo);
    memcpy(token_longo, "nao", 3);
    token_longo[200] = ' ';
    memcpy(token_longo + 201, "metal", sizeof "metal");
    TESTE(auto_frase_contem_negacao(token_longo) == 0);
    memset(texto_longo, 'x', 1800);
    texto_longo[1800] = ' ';
    memcpy(texto_longo + 1801, "não", sizeof "não");
    TESTE(auto_frase_contem_negacao(texto_longo) == 1);

    /* O filtro não distingue negação de menção nem de uso aditivo. */
    TESTE(auto_frase_contem_negacao("O termo 'não' é uma palavra.") == 1);
    TESTE(auto_extrair_fatos("O termo 'não' é uma palavra.", fatos, 2) == 0);
    TESTE(auto_frase_contem_negacao(
              "A casa não só é grande, como também é antiga.") == 1);
    TESTE(auto_extrair_fatos(
              "A casa não só é grande, como também é antiga.", fatos, 2) == 0);
    TESTE(auto_frase_contem_negacao("O céu é azul, sem dúvida.") == 1);
    TESTE(auto_extrair_fatos("O céu é azul, sem dúvida.", fatos, 2) == 0);

    /* Em uma frase composta, a oração negativa suprime também a positiva;
     * frases separadas por ponto são processadas isoladamente. */
    TESTE(auto_extrair_fatos(
              "O ferro é metal, mas o cobre não é metal.", fatos, 2) == 0);
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O ferro é metal. O cobre não é metal.",
                          &stats) == 1);
    TESTE(stats.frases_lidas == 2 && stats.frases_validas == 2);
    TESTE(semmem_query(b->semmem, "ferro", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "metal") == 0);
    TESTE(semmem_fact_confidence(b->semmem, "cobre", "é", "metal") < 0.0f);

    /* Ponto e vírgula também separa orações sem compartilhar a negação. */
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "A prata é metal; o papel não é metal.",
                          &stats) == 1);
    TESTE(stats.frases_lidas == 2 && stats.frases_validas == 2);
    TESTE(semmem_fact_confidence(b->semmem, "prata", "é", "metal") >
          0.89f);
    TESTE(semmem_fact_confidence(b->semmem, "papel", "é", "metal") < 0.0f);

    /* A nova cobertura também protege o caminho real de ingestão. */
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O alumínio tampouco é metal.", &stats) == 1);
    TESTE(semmem_fact_confidence(b->semmem, "alumínio", "é", "metal") <
          0.0f);
    TESTE(semnet_relation_count(b->semnet) == 2);
    brain_destroy(b);
}

/* ---------- Palavra-chave maior que o campo fixo ---------- */

static void teste_lacuna_palavra_chave_longa(void)
{
    KnowledgeGaps *g = gaps_create();
    const KnowledgeGap *lacuna = NULL;
    char palavra[81];
    char colisao[80];
    char pergunta[128];

    TESTE(g != NULL);
    if (g == NULL) {
        return;
    }
    memset(palavra, 'x', sizeof palavra - 1);
    palavra[sizeof palavra - 1] = '\0';
    memcpy(colisao, palavra, 63);
    memset(colisao + 63, 'y', sizeof colisao - 63 - 1);
    colisao[sizeof colisao - 1] = '\0';
    memcpy(pergunta, "qual ", 5);
    memcpy(pergunta + 5, palavra, sizeof palavra - 1);
    pergunta[85] = '?';
    pergunta[86] = '\0';

    TESTE(gaps_register(g, pergunta, NULL) == 1);
    lacuna = gaps_get(g, 0);
    TESTE(lacuna != NULL);
    if (lacuna != NULL) {
        TESTE(strlen(lacuna->question) == 86);
        TESTE(lacuna->keyword_count == 0);
    }
    TESTE(gaps_check_fact(g, colisao, "é", "outro", NULL) == 0);
    TESTE(gaps_count_open(g) == 1);
    gaps_destroy(g);
}

/* ---------- Ler arquivo .txt ---------- */

static void teste_ler_arquivo(void)
{
    char caminho[1024];
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char objeto[64];

    caminho_teste(caminho, sizeof caminho, "cerebro_teste_ler.txt");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    TESTE(escrever_arquivo(caminho,
                           "Marte é vermelho.\n"
                           "A água é líquida.\n") == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_file(b, caminho, &stats) == 1);
    TESTE(stats.frases_validas == 2);
    TESTE(stats.fatos_novos >= 2);
    TESTE(semmem_query(b->semmem, "marte", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "vermelho") == 0);
    TESTE(semmem_query(b->semmem, "água", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "líquida") == 0);
    /* Arquivo inexistente e argumentos nulos: falham sem quebrar. */
    TESTE(auto_learn_file(b, "/caminho/que/nao/existe.txt", &stats) == 0);
    TESTE(auto_learn_file(NULL, caminho, &stats) == 0);
    TESTE(auto_learn_text(NULL, "O ferro é metal.", &stats) == 0);
    TESTE(auto_learn_text(b, NULL, &stats) == 0);
    remove(caminho);
    brain_destroy(b);
}

/* ---------- Modo --auto: pasta com 2 .txt + checkpoint ---------- */

static void teste_auto_pasta(void)
{
    char pasta[1024];
    char arq1[1024];
    char arq2[1024];
    char arq3[1024];
    char ck[1024];
    char ck_arquivo[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    AutoLearnStats stats;
    char objeto[64];

    caminho_teste(pasta, sizeof pasta, "cerebro_teste_auto_pasta");
    snprintf(arq1, sizeof arq1, "%.1010s/a.txt", pasta);
    snprintf(arq2, sizeof arq2, "%.1010s/b.txt", pasta);
    snprintf(arq3, sizeof arq3, "%.1010s/c.md", pasta);
    snprintf(ck, sizeof ck, "%.1000s/checkpoint", pasta);
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    mkdir(pasta, 0755);
    TESTE(escrever_arquivo(arq1, "O ferro é metal.\n") == 1);
    TESTE(escrever_arquivo(arq2,
                           "As abelhas são insetos.\n"
                           "O mel é doce.\n") == 1);
    /* Arquivo .md: deve ser ignorado pelo modo --auto. */
    TESTE(escrever_arquivo(arq3,
                           "Isto não deve ser lido: o xyz é wwww.\n") == 1);
    auto_stats_init(&stats);
    TESTE(auto_learn_folder(b, pasta, NULL, &stats) == 1);
    TESTE(stats.arquivos_lidos == 2);
    TESTE(stats.frases_validas == 3);
    TESTE(stats.fatos_novos >= 3);
    TESTE(semmem_query(b->semmem, "ferro", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "metal") == 0);
    TESTE(semmem_query(b->semmem, "abelhas", "são", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "insetos") == 0);
    TESTE(semmem_query(b->semmem, "mel", "é", objeto,
                       (int)sizeof objeto) == 1);
    TESTE(strcmp(objeto, "doce") == 0);
    TESTE(lexicon_contains(b->lexicon, "xyz") == 0);
    /* O checkpoint foi salvo em <pasta>/checkpoint e carrega. */
    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 != NULL) {
        TESTE(brain_load(b2, ck) == 1);
        TESTE(lexicon_contains(b2->lexicon, "ferro") == 1);
        TESTE(lexicon_contains(b2->lexicon, "abelhas") == 1);
        TESTE(semmem_query(b2->semmem, "ferro", "é", objeto,
                           (int)sizeof objeto) == 1);
        TESTE(strcmp(objeto, "metal") == 0);
        brain_destroy(b2);
    }
    /* Pasta inexistente: falha sem quebrar. */
    TESTE(auto_learn_folder(b, "/pasta/que/nao/existe", NULL, &stats) == 0);
    /* Limpeza: arquivos, checkpoint e pasta de teste. */
    remove(arq1);
    remove(arq2);
    remove(arq3);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/networks.bin", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo,
             "%.1000s/adaptive_network.bin", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo,
             "%.1000s/token_bindings.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/vocabulary.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/facts.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/episodes.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/concepts.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/relations.txt", ck);
    remove(ck_arquivo);
    snprintf(ck_arquivo, sizeof ck_arquivo, "%.1000s/brain.json", ck);
    remove(ck_arquivo);
    rmdir(ck);
    rmdir(pasta);
    brain_destroy(b);
}

static int copiar_arquivo(const char *origem, const char *destino)
{
    unsigned char buffer[8192];
    size_t lidos = 0;
    int ok = 1;
    FILE *entrada = fopen(origem, "rb");
    FILE *saida = NULL;

    if (entrada == NULL) {
        return 0;
    }
    saida = fopen(destino, "wb");
    if (saida == NULL) {
        fclose(entrada);
        return 0;
    }
    while ((lidos = fread(buffer, 1, sizeof buffer, entrada)) > 0) {
        if (fwrite(buffer, 1, lidos, saida) != lidos) {
            ok = 0;
            break;
        }
    }
    if (ferror(entrada)) {
        ok = 0;
    }
    if (fclose(entrada) != 0) {
        ok = 0;
    }
    if (fclose(saida) != 0) {
        ok = 0;
    }
    return ok;
}

static void remover_checkpoint_auto(const char *dir)
{
    static const char *arquivos[] = {
        "networks.bin", "adaptive_network.bin", "token_bindings.txt",
        "vocabulary.txt", "facts.txt", "episodes.txt", "concepts.txt",
        "relations.txt", "brain.json", NULL
    };
    int i = 0;

    for (i = 0; arquivos[i] != NULL; i++) {
        char caminho[1024];

        snprintf(caminho, sizeof caminho, "%.1000s/%s", dir,
                 arquivos[i]);
        remove(caminho);
    }
    rmdir(dir);
}

/* O CLI --auto chama auto_learn_folder; compara com auto_learn_file
 * (rota --ler) e confirma tipos, alias e resposta depois do reload. */
static void teste_auto_corpus_padrao_checkpoint(void)
{
    const char *pergunta = "capital dos EUA?";
    const char *pergunta_desconhecida = "qual a capital de Córdoba?";
    char raiz[1024];
    char pasta[1024];
    char arquivo_corpus[1024];
    char checkpoint[1024];
    char resposta_ler[1024];
    char resposta_auto[1024];
    char resposta_reload[1024];
    Brain *brain_ler = NULL;
    Brain *brain_auto = NULL;
    Brain *brain_reload = NULL;
    AutoLearnStats stats;

    caminho_teste(raiz, sizeof raiz, "cerebro_teste_auto_corpus_eua");
    snprintf(pasta, sizeof pasta, "%.900s/corpus", raiz);
    snprintf(arquivo_corpus, sizeof arquivo_corpus,
             "%.900s/fatos_mundo.txt", pasta);
    snprintf(checkpoint, sizeof checkpoint, "%.900s/checkpoint", raiz);
    remover_checkpoint_auto(checkpoint);
    remove(arquivo_corpus);
    rmdir(pasta);
    rmdir(raiz);

    brain_ler = brain_create("Rota --ler");
    brain_auto = brain_create("Rota --auto");
    TESTE(brain_ler != NULL);
    TESTE(brain_auto != NULL);
    if (brain_ler == NULL || brain_auto == NULL) {
        goto limpeza;
    }

    TESTE(mkdir(raiz, 0755) == 0);
    TESTE(mkdir(pasta, 0755) == 0);
    TESTE(copiar_arquivo("data/fatos_mundo.txt", arquivo_corpus) == 1);

    auto_stats_init(&stats);
    TESTE(auto_learn_file(brain_ler, "data/fatos_mundo.txt", &stats) == 1);
    TESTE(stats.frases_validas > 100);
    TESTE(brain_respond(brain_ler, pergunta, resposta_ler,
                        sizeof resposta_ler) == 1);
    TESTE(semmem_entity_type(brain_ler->semmem, "Estados Unidos") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(brain_ler->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(brain_ler->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(
              brain_ler->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") > 0.0f);

    auto_stats_init(&stats);
    TESTE(auto_learn_folder(brain_auto, pasta, checkpoint, &stats) == 1);
    TESTE(stats.arquivos_lidos == 1);
    TESTE(stats.frases_validas > 100);
    TESTE(semmem_entity_type(brain_auto->semmem, "Estados Unidos") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(brain_auto->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_fact_confidence(
              brain_auto->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") > 0.0f);
    TESTE(brain_respond(brain_auto, pergunta, resposta_auto,
                        sizeof resposta_auto) == 1);
    TESTE(strcmp(resposta_auto, resposta_ler) == 0);

    brain_reload = brain_create("Checkpoint --auto");
    TESTE(brain_reload != NULL);
    if (brain_reload == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(brain_reload, checkpoint) == 1);
    TESTE(semmem_entity_type(brain_reload->semmem, "Estados Unidos") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(brain_reload->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(brain_reload->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(
              brain_reload->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") > 0.0f);
    TESTE(brain_respond(brain_reload, pergunta, resposta_reload,
                        sizeof resposta_reload) == 1);
    TESTE(strcmp(resposta_reload, resposta_ler) == 0);
    TESTE(strcmp(resposta_reload,
                 "A capital dos Estados Unidos é Washington.") == 0);
    TESTE(brain_respond(brain_ler, pergunta_desconhecida, resposta_auto,
                        sizeof resposta_auto) == 0);
    TESTE(brain_respond(brain_reload, pergunta_desconhecida,
                        resposta_reload, sizeof resposta_reload) == 0);

limpeza:
    brain_destroy(brain_ler);
    brain_destroy(brain_auto);
    brain_destroy(brain_reload);
    remover_checkpoint_auto(checkpoint);
    remove(arquivo_corpus);
    rmdir(pasta);
    rmdir(raiz);
}

/* ---------- Limites de seguranca: para de aprender e avisa ---------- */

static void teste_limites(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char motivo[128];

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    /* Limite de neuronios abaixo do que o cerebro ja tem. */
    b->limits.max_neurons = 1;
    TESTE(auto_limites_ok(b, motivo, sizeof motivo) == 0);
    TESTE(motivo[0] != '\0');
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O ferro é metal.", &stats) == 1);
    TESTE(stats.parou_por_limite == 1);
    TESTE(stats.frases_validas == 0);
    TESTE(stats.motivo_limite[0] != '\0');
    TESTE(semmem_count(b->semmem) == 0);
    brain_destroy(b);

    /* Aprendizado desativado nas permissoes tambem bloqueia. */
    b = brain_create("Teste");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    b->permissions.allow_learning = 0;
    TESTE(auto_limites_ok(b, motivo, sizeof motivo) == 0);
    brain_destroy(b);
}

int main(void)
{
    teste_ler_texto_fatos();
    teste_inferencia_parte_de();
    teste_alias_sigla_exige_afirmacao_estrita();
    teste_lixo_ignorado();
    teste_lacuna();
    teste_lacuna_tipo_resposta_cidade();
    teste_tipo_exige_declaracao_positiva_explicita();
    teste_tipo_explicito_sujeito_de_composto();
    teste_tipo_explicito_sujeito_bare_dois_tokens();
    teste_caixa_utf8_declaracoes_tipadas();
    teste_declaracoes_tipadas_nfd_limitado();
    teste_lacuna_nao_fecha_por_palavra_compartilhada();
    teste_lacuna_rejeita_relacao_invertida();
    teste_lacuna_nao_fecha_com_fato_negativo();
    teste_limites_filtro_polaridade();
    teste_lacuna_palavra_chave_longa();
    teste_ler_arquivo();
    teste_auto_pasta();
    teste_auto_corpus_padrao_checkpoint();
    teste_limites();
    printf("\nautônomo (aprendizado): %u passaram, %u falharam\n",
           testes_passaram, testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
