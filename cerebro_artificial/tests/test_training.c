/* test_training.c - Testes do modo de treino (/treinar, --treinar).
 * Padrão igual ao dos outros testes: macros TESTE / CHECK.
 * Cobre: épocas reforçam repetidos, consolidação promove fato repetido,
 * medida de progresso (acerto de próxima palavra) não piora com mais
 * épocas, treino em etapas (parar e retomar = treinar direto), treino
 * respeita limites, arquivo inexistente falha, e antes/depois do treino
 * o cérebro passa a responder um fato consolidado.
 * Em pt-BR. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/brain.h"
#include "../language/lexical_network.h"
#include "../learning/autonomous_learning.h"
#include "../learning/training.h"
#include "../memory/associative_memory.h"
#include "../memory/episodic_memory.h"
#include "../memory/semantic_memory.h"

#define TESTE(nome) static void nome(void)
#define CHECK(cond, msg) do { if (cond) { passaram++; printf("  OK: %s\n", msg); } else { falharam++; printf("  FALHOU: %s (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static int passaram = 0;
static int falharam = 0;

/* Corpus de exemplo: fatos repetidos em contextos diferentes.
 * "capital da França é Paris" aparece 5 vezes; "pássaros são animais"
 * 3 vezes; os demais fatos 1 vez cada (1 vez por época). */
static const char *CORPUS_TREINO =
    "A capital da França é Paris.\n"
    "O café é uma bebida.\n"
    "A capital da França é Paris.\n"
    "A lua é um satélite.\n"
    "A capital da França é Paris.\n"
    "Os pássaros são animais.\n"
    "A capital da França é Paris.\n"
    "O ferro é um metal.\n"
    "Os pássaros são animais.\n"
    "A capital da França é Paris.\n"
    "Os pássaros são animais.\n"
    "O ouro é um metal.\n";

/* Apaga um diretório de treino de uma execução anterior (o treino
 * retoma o estado salvo; para treinar do zero o diretório precisa
 * estar limpo). Só usado com nomes fixos definidos nos testes. */
static void limpar_treino(const char *dir)
{
    char comando[1100];

    snprintf(comando, sizeof comando, "rm -rf %s", dir);
    {
        int rc = system(comando);

        (void)rc;
    }
}

/* Escreve o corpus num arquivo temporário e devolve o caminho. */
static void escrever_corpus(const char *caminho, const char *conteudo)
{
    FILE *f = fopen(caminho, "w");

    if (f == NULL) {
        printf("  FALHOU: não consegui criar %s\n", caminho);
        falharam++;
        return;
    }
    fputs(conteudo, f);
    fclose(f);
}

/* Confiança de um fato na memória semântica (-1 quando ausente). */
static double confianca_fato(Brain *brain, const char *sujeito,
                             const char *relacao, const char *objeto)
{
    if (brain == NULL || brain->semmem == NULL) {
        return -1.0;
    }
    return semmem_fact_confidence(brain->semmem, sujeito, relacao,
                                  objeto);
}

/* O cérebro responde à pergunta com a resposta esperada? */
static int responde(Brain *brain, const char *pergunta,
                    const char *esperado)
{
    char resposta[512];

    resposta[0] = '\0';
    if (brain_respond(brain, pergunta, resposta, sizeof resposta) == 0) {
        return 0;
    }
    return strstr(resposta, esperado) != NULL;
}

TESTE(teste_epocas_reforcam_repetidos)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;
    double conf_repetido = -1.0;
    double conf_unico = -1.0;

    train_stats_init(&stats);
    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    limpar_treino("treino_teste_1epoca");
    ok = train_treinar(brain, "treino_teste_corpus.txt", 1, 1000,
                       "treino_teste_1epoca", 0, &stats);
    CHECK(ok == 1, "treino de 1 época completa");
    CHECK(stats.n_acertos == 1, "1 época registrada");
    CHECK(stats.frases_processadas == 12, "12 frases processadas na época");
    conf_repetido = confianca_fato(brain, "capital", "é", "paris");
    conf_unico = confianca_fato(brain, "café", "é", "uma bebida");
    CHECK(conf_repetido >= 0.9, "fato repetido 5x fica forte (>= 0.9) "
                                "após 1 época");
    CHECK(conf_unico >= 0.55 && conf_unico <= 0.65,
          "fato visto 1x na época fica fraco (~0.6)");
    CHECK(conf_repetido > conf_unico,
          "fato repetido mais forte que fato único");
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_consolidacao_promove_fato_repetido)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;
    double conf = -1.0;

    train_stats_init(&stats);
    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    limpar_treino("treino_teste_3epocas");
    ok = train_treinar(brain, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_3epocas", 0, &stats);
    CHECK(ok == 1, "treino de 3 épocas completa");
    CHECK(stats.fatos_consolidados > 0, "fatos consolidados ao final");
    conf = confianca_fato(brain, "capital", "é", "paris");
    /* 0.94 e nao 0.95: a confianca e float, e 0.95f vale 0.9499999...
     * (menor que o literal double 0.95). */
    CHECK(conf >= 0.94, "fato repetido consolidado chega ao teto (~0.95)");
    conf = confianca_fato(brain, "pássaros", "são", "animais");
    CHECK(conf >= 0.9, "fato repetido 3x por época também fica forte");
    CHECK(responde(brain, "qual é a capital da frança?", "paris"),
          "após treinar, o cérebro responde o fato consolidado");
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_antes_depois_treino)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;

    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    CHECK(!responde(brain, "qual é a capital da frança?", "paris"),
          "antes do treino, o cérebro não sabe a capital da França");
    train_stats_init(&stats);
    limpar_treino("treino_teste_antes_depois");
    ok = train_treinar(brain, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_antes_depois", 0, &stats);
    CHECK(ok == 1, "treino completa");
    CHECK(responde(brain, "qual é a capital da frança?", "paris"),
          "depois do treino, o cérebro responde 'paris'");
    CHECK(responde(brain, "o que são os pássaros?", "animais"),
          "depois do treino, o cérebro responde sobre os pássaros");
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_progresso_nao_piora)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    limpar_treino("treino_teste_progresso");
    ok = train_treinar(brain, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_progresso", 0, &stats);
    CHECK(ok == 1, "treino repetitivo completa");
    CHECK(stats.acertos_epoca[0] >= stats.acerto_base,
          "acerto após a época 1 não é menor que o base");
    CHECK(stats.acertos_epoca[1] >= stats.acertos_epoca[0],
          "acerto da época 2 não é menor que o da época 1");
    CHECK(stats.acertos_epoca[2] >= stats.acertos_epoca[1],
          "acerto da época 3 não é menor que o da época 2");
    CHECK(stats.acertos_epoca[2] > stats.acerto_base,
          "acerto final é maior que o base");
    CHECK(stats.confianca_epoca[0] < stats.confianca_epoca[1] &&
          stats.confianca_epoca[1] < stats.confianca_epoca[2],
          "confiança média dos fatos cresce época após época");
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_treino_em_etapas)
{
    Brain *direto = brain_create("Teste");
    Brain *etapas = NULL;
    TrainStats st_direto;
    TrainStats st_etapas;
    int ok = 0;
    int iteracoes = 0;

    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    /* Treino direto: 3 épocas, etapas grandes. */
    limpar_treino("treino_teste_direto");
    limpar_treino("treino_teste_etapas");
    train_stats_init(&st_direto);
    ok = train_treinar(direto, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_direto", 0, &st_direto);
    CHECK(ok == 1, "treino direto completa");

    /* Treino em etapas: 2 frases por etapa, 1 etapa por chamada,
     * retomando com um cérebro novo a cada vez (como no telefone). */
    train_stats_init(&st_etapas);
    etapas = brain_create("Teste");
    ok = train_treinar(etapas, "treino_teste_corpus.txt", 3, 2,
                       "treino_teste_etapas", 1, &st_etapas);
    CHECK(ok == 1, "primeira etapa do treino em etapas roda");
    CHECK(st_etapas.concluido == 0, "treino em etapas pausa no meio");
    brain_destroy(etapas);
    while (!st_etapas.concluido && iteracoes < 40) {
        etapas = brain_create("Teste");
        train_stats_init(&st_etapas);
        ok = train_retomar(etapas, "treino_teste_etapas", 1, &st_etapas);
        if (!ok) {
            break;
        }
        iteracoes++;
        if (!st_etapas.concluido) {
            brain_destroy(etapas);
            etapas = NULL;
        }
    }
    CHECK(ok == 1, "retomar em etapas completa");
    CHECK(st_etapas.concluido == 1, "treino em etapas conclui");
    CHECK(st_etapas.frases_processadas == st_direto.frases_processadas,
          "etapas: mesmo número de frases processadas que o direto");
    CHECK(st_etapas.fatos_consolidados == st_direto.fatos_consolidados,
          "etapas: mesmos fatos consolidados que o direto");
    CHECK(lexicon_count(etapas->lexicon) ==
          lexicon_count(direto->lexicon),
          "etapas: mesmo vocabulário que o direto");
    CHECK(semmem_count(etapas->semmem) ==
          semmem_count(direto->semmem),
          "etapas: mesmos fatos na memória semântica que o direto");
    CHECK(autoreg_pair_count(etapas->autoreg) ==
          autoreg_pair_count(direto->autoreg),
          "etapas: mesmos pares palavra→próxima que o direto");
    CHECK(assoc_count(etapas->assoc) ==
          assoc_count(direto->assoc),
          "etapas: mesmas associações que o direto");
    CHECK(confianca_fato(etapas, "capital", "é", "paris") ==
          confianca_fato(direto, "capital", "é", "paris"),
          "etapas: mesma confiança do fato repetido que o direto");
    CHECK(responde(etapas, "qual é a capital da frança?", "paris"),
          "etapas: o cérebro retomado responde o fato consolidado");
    brain_destroy(etapas);
    brain_destroy(direto);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_treino_respeita_limites)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    limpar_treino("treino_teste_limites");
    brain->limits.max_neurons = 1; /* limite absurdo: pausa logo */
    ok = train_treinar(brain, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_limites", 0, &stats);
    CHECK(ok == 1, "treino com limite retorna sem travar");
    CHECK(stats.parou_por_limite == 1, "treino pausa quando atinge o limite");
    CHECK(stats.concluido == 0, "treino com limite não se diz concluído");
    CHECK(stats.motivo[0] != '\0', "treino com limite explica o motivo");
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_treino_arquivo_inexistente)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    ok = train_treinar(brain, "nao_existe_este_arquivo.txt", 3, 1000,
                       "treino_teste_inexistente", 0, &stats);
    CHECK(ok == 0, "treino de arquivo inexistente falha");
    CHECK(stats.motivo[0] != '\0', "treino de arquivo inexistente explica");
    brain_destroy(brain);
}

TESTE(teste_retomar_dir_invalido)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    ok = train_retomar(brain, "nao_existe_este_treino", 0, &stats);
    CHECK(ok == 0, "retomar de diretório inválido falha");
    brain_destroy(brain);
}

TESTE(teste_treino_salva_e_carrega)
{
    Brain *brain = brain_create("Teste");
    Brain *outro = NULL;
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    escrever_corpus("treino_teste_corpus.txt", CORPUS_TREINO);
    limpar_treino("treino_teste_salva");
    ok = train_treinar(brain, "treino_teste_corpus.txt", 3, 1000,
                       "treino_teste_salva", 0, &stats);
    CHECK(ok == 1, "treino completa");
    CHECK(stats.concluido == 1, "treino concluído");
    /* O estado do treino fica salvo; um cérebro novo carrega o
     * checkpoint e continua respondendo o fato consolidado. */
    outro = brain_create("Teste");
    CHECK(brain_load(outro, "treino_teste_salva/checkpoint") == 1,
          "checkpoint do treino carrega num cérebro novo");
    CHECK(responde(outro, "qual é a capital da frança?", "paris"),
          "cérebro carregado responde o fato consolidado");
    brain_destroy(outro);
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

int main(void)
{
    printf("=== Treino (/treinar) ===\n");
    teste_epocas_reforcam_repetidos();
    teste_consolidacao_promove_fato_repetido();
    teste_antes_depois_treino();
    teste_progresso_nao_piora();
    teste_treino_em_etapas();
    teste_treino_respeita_limites();
    teste_treino_arquivo_inexistente();
    teste_retomar_dir_invalido();
    teste_treino_salva_e_carrega();
    printf("treino: %d passaram, %d falharam\n", passaram, falharam);
    return falharam == 0 ? 0 : 1;
}
