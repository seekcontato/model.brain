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
    char resposta[1024];
    char objeto[64];
    const char *texto =
        "A capital da França é Paris.\n"
        "O café é uma bebida.\n"
        "A lua é um satélite.\n"
        "Os pássaros são animais.\n";

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, texto, &stats) == 1);
    TESTE(stats.frases_validas == 4);
    TESTE(stats.fatos_novos >= 4);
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
    /* O cerebro passa a responder sobre o que leu. */
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "paris") != NULL);
    TESTE(brain_respond(b, "o que são os pássaros?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "animais") != NULL);
    TESTE(brain_respond(b, "o que é o café?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "bebida") != NULL);
    brain_destroy(b);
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
    TESTE(strstr(resposta, "paris") != NULL);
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
    teste_lixo_ignorado();
    teste_lacuna();
    teste_ler_arquivo();
    teste_auto_pasta();
    teste_limites();
    printf("\nautônomo (aprendizado): %u passaram, %u falharam\n",
           testes_passaram, testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
