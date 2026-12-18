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
#include <sys/stat.h>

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
    "França é um país.\n"
    "Paris é uma cidade.\n"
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

/* Cria um corpus em caminho longo para cobrir o campo "arquivo=" do estado. */
static int escrever_corpus_caminho_longo(char *caminho, size_t capacidade,
                                         const char *raiz,
                                         size_t tamanho_caminho)
{
    const size_t tamanho_componente = 240;
    size_t usados = 0;
    size_t tamanho_nome = 0;
    int nivel = 0;
    FILE *f = NULL;

    if (caminho == NULL || capacidade == 0 || raiz == NULL ||
        tamanho_caminho >= capacidade || mkdir(raiz, 0700) != 0) {
        return 0;
    }
    usados = strlen(raiz);
    if (usados >= capacidade) {
        return 0;
    }
    memcpy(caminho, raiz, usados + 1);
    for (nivel = 0; nivel < 4; nivel++) {
        if (usados + 1 + tamanho_componente + 1 > capacidade) {
            return 0;
        }
        caminho[usados++] = '/';
        memset(caminho + usados, 'a' + nivel, tamanho_componente);
        usados += tamanho_componente;
        caminho[usados] = '\0';
        if (mkdir(caminho, 0700) != 0) {
            return 0;
        }
    }
    if (tamanho_caminho <= usados + 1 + 4) {
        return 0;
    }
    tamanho_nome = tamanho_caminho - usados - 1;
    if (tamanho_nome > 255) {
        return 0;
    }
    caminho[usados++] = '/';
    memset(caminho + usados, 'f', tamanho_nome - 4);
    memcpy(caminho + usados + tamanho_nome - 4, ".txt", 4);
    caminho[tamanho_caminho] = '\0';

    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    fputs(CORPUS_TREINO, f);
    return fclose(f) == 0;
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
    CHECK(stats.frases_processadas == 14, "14 frases processadas na época");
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
    CHECK(responde(brain, "qual é a capital da frança?", "Paris"),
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
    CHECK(responde(brain, "qual é a capital da frança?", "Paris"),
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
    CHECK(responde(etapas, "qual é a capital da frança?", "Paris"),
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

TESTE(teste_treino_negacao_nao_fecha_lacuna)
{
    Brain *brain = brain_create("Teste");
    TrainStats stats;
    const char *corpus = "treino_teste_lacuna_negacao.txt";
    const char *dir_treino = "treino_teste_lacuna_negacao_estado";
    const char *corpus_pergunta = "treino_teste_lacuna_pergunta.txt";
    const char *dir_pergunta = "treino_teste_lacuna_pergunta_estado";
    int ok = 0;

    if (brain == NULL) {
        CHECK(0, "cérebro criado para teste de negação no treino");
        return;
    }
    train_stats_init(&stats);
    limpar_treino(dir_treino);
    CHECK(auto_register_gap(brain, "o que é o ferro?") == 1,
          "lacuna registrada antes do treino negativo");
    escrever_corpus(corpus, "O ferro NÃO é metal.\n");
    ok = train_treinar(brain, corpus, 1, 100, dir_treino, 0, &stats);
    CHECK(ok == 1 && stats.concluido == 1,
          "treino negativo termina normalmente");
    CHECK(auto_gaps_abertas(brain) == 1,
          "frase negativa do treino não fecha a lacuna");
    CHECK(semmem_fact_confidence(brain->semmem, "ferro", "é", "metal") <
              0.0f,
          "frase negativa do treino não cria fato afirmativo");
    CHECK(semnet_relation_count(brain->semnet) == 0,
          "frase negativa do treino não cria relação afirmativa");

    /* Uma pergunta não fecha contexto mesmo quando o candidato já é City. */
    brain_learn_text(brain, "Tóquio é uma cidade.", 1);
    brain_learn_text(brain, "Japão é um país.", 1);
    CHECK(semmem_entity_type(brain->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY,
          "declaração positiva tipa o candidato antes do treino interrogativo");
    CHECK(auto_register_gap(brain, "qual é a capital do Japão?") == 1,
          "lacuna de capital registrada antes da pergunta no treino");
    CHECK(auto_gaps_abertas(brain) == 2,
          "a lacuna negativa anterior continua aberta");
    train_stats_init(&stats);
    limpar_treino(dir_pergunta);
    escrever_corpus(corpus_pergunta, "A capital do Japão é Tóquio?\n");
    ok = train_treinar(brain, corpus_pergunta, 1, 100, dir_pergunta, 0,
                       &stats);
    CHECK(ok == 1 && stats.concluido == 1,
          "treino de frase interrogativa termina normalmente");
    CHECK(auto_gaps_abertas(brain) == 2,
          "pergunta contextual no treino não fecha lacuna");
    CHECK(semmem_entity_type(brain->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY,
          "pergunta no treino não altera o tipo explícito do candidato");
    brain_destroy(brain);
    remove(corpus);
    remove(corpus_pergunta);
    limpar_treino(dir_treino);
    limpar_treino(dir_pergunta);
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
    CHECK(responde(outro, "qual é a capital da frança?", "Paris"),
          "cérebro carregado responde o fato consolidado");
    brain_destroy(outro);
    brain_destroy(brain);
    remove("treino_teste_corpus.txt");
}

TESTE(teste_treino_corpus_padrao_tipos_alias_checkpoint)
{
    const char *dir = "treino_teste_corpus_padrao_tipado";
    const char *pergunta = "capital dos EUA?";
    const char *pergunta_desconhecida = "qual a capital de Córdoba?";
    Brain *treinado = brain_create("Treino do corpus padrão");
    Brain *referencia_ler = brain_create("Referência /ler");
    Brain *recarregado = NULL;
    TrainStats treino;
    AutoLearnStats leitura;
    char resposta_treino[1024];
    char resposta_ler[1024];
    char resposta_reload[1024];
    int ok = 0;

    limpar_treino(dir);
    CHECK(treinado != NULL && referencia_ler != NULL,
          "cérebros criados para comparar treino e /ler");
    if (treinado == NULL || referencia_ler == NULL) {
        goto limpeza;
    }

    train_stats_init(&treino);
    ok = train_treinar(treinado, "data/fatos_mundo.txt", 1, 1000,
                       dir, 0, &treino);
    CHECK(ok == 1 && treino.concluido == 1,
          "treino do corpus padrão conclui e salva checkpoint");
    CHECK(treino.frases_por_epoca > 100 &&
          treino.frases_processadas == treino.frases_por_epoca,
          "treino processa o corpus padrão inteiro");

    auto_stats_init(&leitura);
    CHECK(auto_learn_file(referencia_ler, "data/fatos_mundo.txt",
                          &leitura) == 1,
          "rota /ler aprende o mesmo corpus como referência");
    CHECK(brain_respond(referencia_ler, pergunta, resposta_ler,
                        sizeof resposta_ler) == 1,
          "/ler responde capital dos EUA");
    CHECK(brain_respond(treinado, pergunta, resposta_treino,
                        sizeof resposta_treino) == 1,
          "treino responde capital dos EUA antes do reload");
    CHECK(strcmp(resposta_treino, resposta_ler) == 0 &&
          strcmp(resposta_treino,
                 "A capital dos Estados Unidos é Washington.") == 0,
          "resposta do treino coincide com /ler e com Washington");

    recarregado = brain_create("Treino recarregado");
    CHECK(recarregado != NULL,
          "cérebro criado para recarregar checkpoint do treino");
    if (recarregado == NULL) {
        goto limpeza;
    }
    CHECK(brain_load(recarregado,
                     "treino_teste_corpus_padrao_tipado/checkpoint") == 1,
          "checkpoint do corpus treinado carrega");
    CHECK(semmem_entity_type(recarregado->semmem, "Estados Unidos") ==
              SEMANTIC_ENTITY_COUNTRY &&
          semmem_entity_type(recarregado->semmem, "Washington") ==
              SEMANTIC_ENTITY_CITY,
          "reload preserva Country e City declarados no corpus");
    CHECK(semmem_entity_type(recarregado->semmem, "EUA") ==
              SEMANTIC_ENTITY_UNKNOWN &&
          semmem_fact_confidence(
              recarregado->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") > 0.0f,
          "reload preserva alias explícito sem tipar EUA");
    CHECK(semmem_entity_type(recarregado->semmem, "Córdoba") ==
              SEMANTIC_ENTITY_UNKNOWN,
          "entidade não declarada permanece Unknown após treino");
    CHECK(brain_respond(recarregado, pergunta, resposta_reload,
                        sizeof resposta_reload) == 1 &&
          strcmp(resposta_reload, resposta_ler) == 0,
          "checkpoint treinado responde como /ler após reload");
    CHECK(brain_respond(referencia_ler, pergunta_desconhecida,
                        resposta_ler, sizeof resposta_ler) == 0 &&
          brain_respond(recarregado, pergunta_desconhecida,
                        resposta_reload, sizeof resposta_reload) == 0,
          "pergunta sobre país Unknown falha fechado em /ler e após treino");

limpeza:
    brain_destroy(treinado);
    brain_destroy(referencia_ler);
    brain_destroy(recarregado);
    limpar_treino(dir);
}

TESTE(teste_treino_capitais_ambiguas_fail_closed)
{
    const char *arquivo = "treino_teste_capital_ambiguo.txt";
    const char *dir = "treino_teste_capital_ambiguo";
    Brain *treinado = brain_create("Treino ambíguo");
    Brain *recarregado = NULL;
    TrainStats treino;
    char resposta[1024];
    int ok = 0;

    limpar_treino(dir);
    CHECK(treinado != NULL, "cérebro criado para treino ambíguo");
    if (treinado == NULL) {
        goto limpeza;
    }
    escrever_corpus(arquivo,
                    "Japão é um país.\n"
                    "Tóquio é uma cidade.\n"
                    "Osaka é uma cidade.\n"
                    "A capital do Japão é Tóquio.\n"
                    "A capital do Japão é Osaka.\n");
    train_stats_init(&treino);
    ok = train_treinar(treinado, arquivo, 1, 1000, dir, 0, &treino);
    CHECK(ok == 1 && treino.concluido == 1,
          "treino com duas capitais conclui e salva checkpoint");

    recarregado = brain_create("Ambiguidade recarregada");
    CHECK(recarregado != NULL, "cérebro criado para recarregar ambiguidade");
    if (recarregado == NULL) {
        goto limpeza;
    }
    CHECK(brain_load(recarregado,
                     "treino_teste_capital_ambiguo/checkpoint") == 1,
          "checkpoint de capitais ambíguas carrega");
    CHECK(semmem_entity_type(recarregado->semmem, "Japão") ==
              SEMANTIC_ENTITY_COUNTRY &&
          semmem_entity_type(recarregado->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(recarregado->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY,
          "tipos explícitos dos candidatos sobrevivem ao treino e reload");
    CHECK(brain_respond(recarregado, "qual é a capital do Japão?", resposta,
                        sizeof resposta) == 0,
          "treino não escolhe arbitrariamente entre duas capitais");
    CHECK(strstr(resposta, "mais de uma cidade") != NULL &&
          strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "Osaka") == NULL,
          "resposta da ambiguidade é fail-closed após reload");

limpeza:
    brain_destroy(treinado);
    brain_destroy(recarregado);
    remove(arquivo);
    limpar_treino(dir);
}

TESTE(teste_treino_etapas_preserva_tipos_alias_e_fail_closed)
{
    static const char *corpus =
        "Estados Unidos é um país.\n"
        "EUA é sigla de Estados Unidos.\n"
        "Washington é uma cidade.\n"
        "A capital dos Estados Unidos é Washington.\n"
        "Japão é um país.\n"
        "Tóquio é uma cidade.\n"
        "Osaka é uma cidade.\n"
        "A capital do Japão é Tóquio.\n"
        "A capital do Japão é Osaka.\n";
    const char *arquivo = "treino_teste_tipos_alias_retomada.txt";
    const char *dir_direto = "treino_teste_tipos_alias_direto";
    const char *dir_retomada = "treino_teste_tipos_alias_retomada";
    Brain *direto = brain_create("Treino direto tipado");
    Brain *retomado = NULL;
    Brain *direto_reload = NULL;
    Brain *retomada_reload = NULL;
    TrainStats stats_direto;
    TrainStats stats_retomada;
    char resposta_direta[1024];
    char resposta_retomada[1024];
    char desconhecida_direta[1024];
    char desconhecida_retomada[1024];
    char ambigua_direta[1024];
    char ambigua_retomada[1024];
    int ok = 0;
    int retomadas = 0;
    int sabe_ambigua_direto = 0;
    int sabe_ambigua_retomada = 0;

    limpar_treino(dir_direto);
    limpar_treino(dir_retomada);
    escrever_corpus(arquivo, corpus);
    CHECK(direto != NULL, "cérebro criado para treino direto tipado");
    if (direto == NULL) {
        goto limpeza;
    }

    train_stats_init(&stats_direto);
    ok = train_treinar(direto, arquivo, 2, 1000, dir_direto, 0,
                       &stats_direto);
    CHECK(ok == 1 && stats_direto.concluido == 1,
          "treino direto tipado completa duas épocas");

    retomado = brain_create("Treino pausado tipado");
    CHECK(retomado != NULL, "cérebro criado para treino pausado");
    if (retomado == NULL) {
        goto limpeza;
    }
    train_stats_init(&stats_retomada);
    ok = train_treinar(retomado, arquivo, 2, 3, dir_retomada, 1,
                       &stats_retomada);
    CHECK(ok == 1 && stats_retomada.concluido == 0 &&
          stats_retomada.parou_por_etapas == 1,
          "treino tipado pausa após salvar a primeira etapa");
    brain_destroy(retomado);
    retomado = NULL;

    while (!stats_retomada.concluido && retomadas < 20) {
        retomado = brain_create("Retomada tipada");
        if (retomado == NULL) {
            break;
        }
        train_stats_init(&stats_retomada);
        ok = train_retomar(retomado, dir_retomada, 1, &stats_retomada);
        if (!ok) {
            break;
        }
        retomadas++;
        if (!stats_retomada.concluido) {
            brain_destroy(retomado);
            retomado = NULL;
        }
    }
    CHECK(ok == 1 && stats_retomada.concluido == 1 && retomadas < 20,
          "--retomar conclui após reinícios entre etapas");
    if (ok != 1 || !stats_retomada.concluido || retomado == NULL) {
        goto limpeza;
    }
    CHECK(stats_direto.frases_processadas ==
              stats_retomada.frases_processadas &&
          stats_direto.fatos_consolidados ==
              stats_retomada.fatos_consolidados,
          "treino retomado processa e consolida o mesmo que o direto");

    direto_reload = brain_create("Checkpoint direto");
    retomada_reload = brain_create("Checkpoint retomado");
    CHECK(direto_reload != NULL && retomada_reload != NULL,
          "cérebros criados para recarregar os dois checkpoints");
    if (direto_reload == NULL || retomada_reload == NULL) {
        goto limpeza;
    }
    CHECK(brain_load(direto_reload,
                     "treino_teste_tipos_alias_direto/checkpoint") == 1 &&
          brain_load(retomada_reload,
                     "treino_teste_tipos_alias_retomada/checkpoint") == 1,
          "checkpoints direto e retomado recarregam");
    CHECK(semmem_entity_type(direto_reload->semmem, "Estados Unidos") ==
              SEMANTIC_ENTITY_COUNTRY &&
          semmem_entity_type(retomada_reload->semmem, "Estados Unidos") ==
              SEMANTIC_ENTITY_COUNTRY &&
          semmem_entity_type(direto_reload->semmem, "Washington") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(retomada_reload->semmem, "Washington") ==
              SEMANTIC_ENTITY_CITY,
          "ambos os checkpoints preservam Country e City");
    CHECK(semmem_entity_type(direto_reload->semmem, "EUA") ==
              SEMANTIC_ENTITY_UNKNOWN &&
          semmem_entity_type(retomada_reload->semmem, "EUA") ==
              SEMANTIC_ENTITY_UNKNOWN &&
          semmem_fact_confidence(
              direto_reload->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") > 0.0f &&
          semmem_fact_confidence(
              direto_reload->semmem, "eua", SEMANTIC_RELATION_COUNTRY_ALIAS,
              "estados unidos") ==
              semmem_fact_confidence(
                  retomada_reload->semmem, "eua",
                  SEMANTIC_RELATION_COUNTRY_ALIAS, "estados unidos"),
          "ambos preservam o alias sigla de sem tipar EUA");
    CHECK(semmem_entity_type(direto_reload->semmem, "Córdoba") ==
              SEMANTIC_ENTITY_UNKNOWN &&
          semmem_entity_type(retomada_reload->semmem, "Córdoba") ==
              SEMANTIC_ENTITY_UNKNOWN,
          "Córdoba não tipada permanece Unknown nos dois checkpoints");
    CHECK(semmem_entity_type(direto_reload->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(retomada_reload->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(direto_reload->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(retomada_reload->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY,
          "tipos City dos candidatos conflitantes sobrevivem aos dois caminhos");
    CHECK(semmem_fact_confidence(direto_reload->semmem, "capital", "é",
                                 "tóquio") ==
              semmem_fact_confidence(retomada_reload->semmem, "capital", "é",
                                     "tóquio") &&
          semmem_fact_confidence(direto_reload->semmem, "capital", "é",
                                 "osaka") ==
              semmem_fact_confidence(retomada_reload->semmem, "capital", "é",
                                     "osaka"),
          "confianças das capitais conflitantes coincidem após reload");

    CHECK(brain_respond(direto_reload, "capital dos EUA?", resposta_direta,
                        sizeof resposta_direta) == 1 &&
          brain_respond(retomada_reload, "capital dos EUA?",
                        resposta_retomada, sizeof resposta_retomada) == 1 &&
          strcmp(resposta_direta, resposta_retomada) == 0 &&
          strcmp(resposta_direta,
                 "A capital dos Estados Unidos é Washington.") == 0,
          "ambos respondem EUA/Washington da mesma forma após reload");
    CHECK(brain_respond(direto_reload, "qual a capital de Córdoba?",
                        desconhecida_direta,
                        sizeof desconhecida_direta) == 0 &&
          brain_respond(retomada_reload, "qual a capital de Córdoba?",
                        desconhecida_retomada,
                        sizeof desconhecida_retomada) == 0,
          "ambos recusam a consulta de Córdoba sem tipo");
    sabe_ambigua_direto = brain_respond(
        direto_reload, "qual é a capital do Japão?", ambigua_direta,
        sizeof ambigua_direta);
    sabe_ambigua_retomada = brain_respond(
        retomada_reload, "qual é a capital do Japão?", ambigua_retomada,
        sizeof ambigua_retomada);
    CHECK(sabe_ambigua_direto == 0 && sabe_ambigua_retomada == 0 &&
          strstr(ambigua_direta, "mais de uma cidade") != NULL &&
          strstr(ambigua_retomada, "mais de uma cidade") != NULL &&
          strstr(ambigua_direta, "Tóquio") == NULL &&
          strstr(ambigua_direta, "Osaka") == NULL &&
          strcmp(ambigua_direta, ambigua_retomada) == 0,
          "ambos mantêm a ambiguidade fail-closed após reload");

limpeza:
    brain_destroy(direto);
    brain_destroy(retomado);
    brain_destroy(direto_reload);
    brain_destroy(retomada_reload);
    remove(arquivo);
    limpar_treino(dir_direto);
    limpar_treino(dir_retomada);
}

TESTE(teste_retomada_caminho_longo)
{
    const char *raiz = "treino_teste_arq_longo";
    const char *dir_treino = "treino_teste_estado_longo";
    char corpus[1024];
    Brain *brain = brain_create("Teste");
    Brain *retomado = NULL;
    TrainStats stats;
    int ok = 0;

    train_stats_init(&stats);
    limpar_treino(raiz);
    limpar_treino(dir_treino);
    if (!escrever_corpus_caminho_longo(corpus, sizeof corpus, raiz, 1018)) {
        CHECK(0, "cria corpus em caminho de 1018 bytes");
        brain_destroy(brain);
        limpar_treino(raiz);
        return;
    }
    CHECK(strlen(corpus) == 1018, "caminho de corpus tem 1018 bytes");
    ok = train_treinar(brain, corpus, 1, 1, dir_treino, 1, &stats);
    CHECK(ok == 1 && stats.frases_processadas == 1,
          "primeira etapa salva o caminho longo completo");
    brain_destroy(brain);

    retomado = brain_create("Teste");
    train_stats_init(&stats);
    ok = train_retomar(retomado, dir_treino, 1, &stats);
    CHECK(ok == 1, "retoma treino com caminho longo salvo");
    CHECK(stats.frases_processadas == 2,
          "retomada reabre o corpus completo e processa a próxima frase");
    brain_destroy(retomado);
    remove(corpus);
    limpar_treino(raiz);
    limpar_treino(dir_treino);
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
    teste_treino_negacao_nao_fecha_lacuna();
    teste_treino_arquivo_inexistente();
    teste_retomar_dir_invalido();
    teste_treino_salva_e_carrega();
    teste_treino_corpus_padrao_tipos_alias_checkpoint();
    teste_treino_capitais_ambiguas_fail_closed();
    teste_treino_etapas_preserva_tipos_alias_e_fail_closed();
    teste_retomada_caminho_longo();
    printf("treino: %d passaram, %d falharam\n", passaram, falharam);
    return falharam == 0 ? 0 : 1;
}
