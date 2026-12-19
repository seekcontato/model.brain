/* test_respostas.c - Testes das respostas melhoradas: melhor lembranca
 * como GUIA da geracao (uma frase so, sem despejar tudo), limiar de
 * relevancia, identidade, saudacoes, compatibilidade com checkpoint
 * v1 (formato antigo) e latencia de parede com 1.304 episodios fixos.
 * O modelo autorregressivo guia perguntas comuns; o template estrito
 * de capital exige Country/City explícitos e retorna o fato aprendido.
 * Por isso as checagens de conteudo sao insensiveis a maiusculas
 * (contem_ci).
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "communication/dialogue.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "learning/autonomous_learning.h"
#include "learning/knowledge_gap.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "storage/checkpoint.h"
#include "storage/neural_storage.h"
#include "storage/vocabulary_storage.h"
#include "legacy_network_fixture.h"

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

/* Tempo de parede monotônico: inclui espera por locks e escalonamento,
 * ao contrário de clock(), que mede tempo de CPU do processo. */
static double tempo_monotonico_ms(void)
{
    struct timespec agora;

    if (clock_gettime(CLOCK_MONOTONIC, &agora) != 0) {
        return -1.0;
    }
    return (double)agora.tv_sec * 1000.0 +
           (double)agora.tv_nsec / 1000000.0;
}

static int comparar_latencias(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x > y) - (x < y);
}

/* brain_respond registra cada turno como episódio. Removemos só esse
 * registro, mantendo fixa a memória pesquisada em cada amostra; o lock
 * protege a estrutura compartilhada com o worker. */
static void restaurar_episodios(Brain *brain, unsigned int quantidade)
{
    pthread_mutex_lock(&brain->lock);
    brain->episodic->count = quantidade;
    pthread_mutex_unlock(&brain->lock);
}

/* 1 se texto contem agulha, ignorando maiusculas e minusculas; os fatos
 * retornados pelo template estrito preservam a grafia aprendida. */
static int contem_ci(const char *texto, const char *agulha)
{
    char baixa[1024];
    size_t i = 0;
    size_t n = 0;

    if (texto == NULL || agulha == NULL) {
        return 0;
    }
    while (texto[i] != '\0' && n + 1 < sizeof baixa) {
        unsigned char c = (unsigned char)texto[i];

        if (c >= 'A' && c <= 'Z') {
            baixa[n++] = (char)(c + ('a' - 'A'));
            i++;
        } else if (c == 0xC3 && texto[i + 1] != '\0') {
            unsigned char d = (unsigned char)texto[i + 1];

            baixa[n++] = (char)c;
            i++;
            if (d >= 0x80 && d <= 0x9E && d != 0x97) {
                baixa[n++] = (char)(d + 0x20);
            } else {
                baixa[n++] = (char)d;
            }
            i++;
        } else {
            baixa[n++] = (char)c;
            i++;
        }
    }
    baixa[n] = '\0';
    return strstr(baixa, agulha) != NULL;
}

/* Monta um caminho de teste: $TMPDIR/<nome> quando existir, senao
 * ./<nome> no diretorio atual (mesmo padrao do test_brain: no Termux
 * o /tmp pode nao existir ou nao ser gravavel). */
static void caminho_teste(char *dst, size_t dst_size, const char *nome)
{
    const char *tmp = getenv("TMPDIR");

    if (tmp != NULL && tmp[0] != '\0') {
        snprintf(dst, dst_size, "%s/%s", tmp, nome);
    } else {
        snprintf(dst, dst_size, "./%s", nome);
    }
}

/* Remove os arquivos de um checkpoint de teste e o diretorio
 * (melhor esforco: ignora falhas). */
static void remover_diretorio_teste(const char *dir)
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

/* Ensina o cerebro de teste com o mesmo conteudo da demonstracao
 * real: fatos, dialogos e uma frase generica sem relacao. */
static void ensinar_demo(Brain *b)
{
    brain_learn_text(b, "França é um país", 1);
    brain_learn_text(b, "Paris é uma cidade", 1);
    brain_learn_text(b, "A capital da França é Paris", 1);
    brain_learn_text(b, "O café é uma bebida", 1);
    brain_learn_text(b, "Os pássaros são animais", 1);
    brain_learn_text(b, "Assistente: Tudo bem, obrigado.", 0);
    brain_learn_text(b, "Você: Me conta uma curiosidade sobre uma rede neural.", 0);
    brain_learn_text(b, "IA: Uma rede neural influencia a maneira como entendemos o mundo.", 0);
    brain_learn_text(b, "Você: Quem é você?", 0);
    brain_learn_text(b, "Você: Quem criou você?", 0);
    brain_learn_text(b, "Estude em blocos curtos e faça pausas pequenas entre eles.", 0);
    brain_learn_text(b, "cachorro é animal", 1);
}

/* ---------- Melhor lembranca vence: uma frase so ---------- */

static void teste_melhor_lembranca(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    ensinar_demo(b);
    /* Fato com resposta direta: uma frase, sem despejar as outras
     * lembrancas e sem o fato "de" (parte-de nao responde "o que e?").
     * O template de capital tipado retorna a alegação factual aprendida. */
    soube = brain_respond(b, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(contem_ci(resposta, "capital da frança é paris") != 0);
    TESTE(strstr(resposta, "Lembrança") == NULL);
    TESTE(strstr(resposta, "Sobre") == NULL);
    TESTE(strstr(resposta, "capital de frança") == NULL);
    /* Resposta de dialogo: a fala do Assistente, nao a pergunta.
     * Gerada ("Tudo bem obrigado."), sem a virgula da frase original. */
    soube = brain_respond(b, "oi tudo bem", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(contem_ci(resposta, "tudo bem") != 0);
    TESTE(contem_ci(resposta, "obrigado") != 0);
    TESTE(strstr(resposta, "Lembrança") == NULL);
    /* Curiosidade sobre rede neural: a resposta da IA, numa frase. */
    soube = brain_respond(b, "me conta uma curiosidade sobre uma rede neural",
                          resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(contem_ci(resposta, "rede neural influencia") != 0);
    TESTE(strstr(resposta, "Lembrança") == NULL);
    brain_destroy(b);
}

/* ---------- Limiar de relevancia: sem relacao -> pede contexto ---------- */

static void teste_limiar_relevancia(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    ensinar_demo(b);
    /* Pedido sem relacao com o treino pede contexto, sem reciclar fatos
     * laterais como resposta. */
    soube = brain_respond(b, "faça o need for speed em 3d tipo saindo a cara de jogo em html multiplataforma uma cidades gigante",
                          resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "contexto") != NULL ||
          strstr(resposta, "reformular") != NULL);
    TESTE(strstr(resposta, "Estude em blocos") == NULL);
    TESTE(strstr(resposta, "café é uma bebida") == NULL);
    TESTE(auto_gaps_abertas(b) == 0);
    /* Pergunta sobre algo que nao foi ensinado tambem nao sabe. */
    soube = brain_respond(b, "qual é a capital do japão?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    brain_destroy(b);
}

/* ---------- Inferencia de categorias na conversa comum ---------- */

static void teste_inferencia_categoria(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "cachorro é mamífero", 1);
    brain_learn_text(b, "mamífero é animal", 1);
    soube = brain_respond(b, "cachorro é um animal?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "cachorro é um animal") != NULL);
    TESTE(strstr(resposta, "2 elos") != NULL);

    soube = brain_respond(b, "elefante é mamífero?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL);
    TESTE(auto_gaps_abertas(b) == 1);
    brain_destroy(b);
}

/* ---------- Fato sem confianca nao pode sustentar uma resposta ---------- */

static void teste_confianca_zero_nao_responde(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Pinguins são aves.", 1);
    pthread_mutex_lock(&b->lock);
    TESTE(semmem_reinforce_fact(b->semmem, "pinguins", "são", "aves",
                                -0.9f) == 1);
    pthread_mutex_unlock(&b->lock);
    TESTE(semmem_fact_confidence(b->semmem, "pinguins", "são", "aves") ==
          0.0f);
    soube = brain_respond(b, "pinguins são aves?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL);
    brain_destroy(b);
}

/* ---------- Relacao nao transitiva: consulta exata de "de" ---------- */

static void teste_relacao_de_direta(void)
{
    Brain *b = brain_create("Teste");
    AutoLearnStats stats;
    char resposta[1024];
    int soube;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, "O livro de João.", &stats) == 1);
    TESTE(semmem_fact_confidence(b->semmem, "livro", "de", "joão") >
          0.89f);
    soube = brain_respond(b, "O livro de João?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(contem_ci(resposta, "livro de joão") != 0);
    soube = brain_respond(b, "O livro de Maria?", resposta, sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL);
    /* O fato “livro de João” não autoriza invertê-lo em “João de livro”. */
    soube = brain_respond(b, "João de livro?", resposta, sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL);
    brain_destroy(b);
}

/* ---------- Identidade: quem e, quem criou, qual o nome ---------- */

static void teste_identidade(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    /* Sem nenhum treino: a identidade e conhecimento embutido. */
    soube = brain_respond(b, "quem é você?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Cérebro Neural") != NULL);
    soube = brain_respond(b, "quem te criou?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Sergio") != NULL);
    soube = brain_respond(b, "quem criou você?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Sergio") != NULL);
    soube = brain_respond(b, "qual é o seu nome?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Cérebro Neural") != NULL);
    soube = brain_respond(b, "o que você é?", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Cérebro Neural") != NULL);
    brain_destroy(b);
}

/* ---------- Saudacoes: oi/ola/bom dia respondem, nao viram lacuna ---------- */

static void teste_saudacoes(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    soube = brain_respond(b, "oi", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    TESTE(strstr(resposta, "Senhor") != NULL);
    soube = brain_respond(b, "OLÁ", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    soube = brain_respond(b, "Bom dia", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Bom dia") != NULL);
    soube = brain_respond(b, "eai", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    soube = brain_respond(b, "boa noite", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Boa noite") != NULL);
    /* Saudacao nao vira lacuna de conhecimento. */
    TESTE(gaps_count(b->gaps) == 0);
    TESTE(auto_gaps_abertas(b) == 0);
    brain_destroy(b);
}

/* ---------- Fallback natural sem inventar fatos ---------- */

static void teste_fallback_conversacional_seguro(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    unsigned int fatos_antes = 0;
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    fatos_antes = b->semmem->count;
    soube = brain_respond(b, "bem sei lá", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "contexto") != NULL ||
          strstr(resposta, "adivinhar") != NULL);
    TESTE(auto_gaps_abertas(b) == 0);
    TESTE(b->semmem->count == fatos_antes);
    brain_destroy(b);

    b = brain_create("Teste");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    fatos_antes = b->semmem->count;
    soube = brain_respond(b, "cerebro", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "palavra") != NULL);
    TESTE(strstr(resposta, "contexto") != NULL);
    TESTE(strstr(resposta, "Não sei responder") == NULL);
    TESTE(auto_gaps_abertas(b) == 0);
    TESTE(b->semmem->count == fatos_antes);
    brain_destroy(b);
}

/* ---------- Compatibilidade: checkpoint v1 (formato antigo) ---------- */

/* Escreve um arquivo de texto no checkpoint (formato v1 documentado). */
static int escrever_texto(const char *caminho, const char *conteudo)
{
    FILE *f = fopen(caminho, "w");

    if (f == NULL) {
        return 0;
    }
    fputs(conteudo, f);
    return fclose(f) == 0;
}

static void teste_checkpoint_v1(void)
{
    char dir[1024];
    char caminho[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    char resposta[1024];
    int soube = 0;

    /* A escrita atual e v2; esta fixture exercita a rota de leitura v1. */
    TESTE(NEURAL_STORAGE_VERSION == 2);
    TESTE(NEURAL_STORAGE_LEGACY_VERSION == 1);
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    caminho_teste(dir, sizeof dir, "cerebro_teste_checkpoint_v1");
    remover_diretorio_teste(dir);
    if (mkdir(dir, 0755) != 0) {
        TESTE(0); /* nao conseguiu criar o diretorio de teste */
        brain_destroy(b);
        return;
    }
    brain_learn_text(b, "cachorro é animal", 1);
    brain_learn_text(b, "A capital da França é Paris", 1);
    brain_tick(b);
    brain_tick(b);

    /* networks.bin e vocabulary.txt no formato v1; os demais arquivos
     * escritos a mao no formato de texto
     * documentado do checkpoint v1. */
    snprintf(caminho, sizeof caminho, "%.1000s/networks.bin", dir);
    TESTE(test_write_legacy_network_v1(b->linguistic->networks[0],
                                       caminho) == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/vocabulary.txt", dir);
    TESTE(vocabulary_storage_save(b->lexicon, caminho) == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/facts.txt", dir);
    TESTE(escrever_texto(caminho,
                         "cachorro|é|animal|0.900\n"
                         "capital|é|paris|0.900\n"
                         "capital|de|frança|0.900\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/episodes.txt", dir);
    TESTE(escrever_texto(caminho,
                         "2|0.900|Aprendeu: A capital da França é Paris\n"
                         "1|0.900|Aprendeu: cachorro é animal\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/concepts.txt", dir);
    TESTE(escrever_texto(caminho, "capital\nparis\ncachorro\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/relations.txt", dir);
    TESTE(escrever_texto(caminho, "capital|paris|1|0.900\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/brain.json", dir);
    TESTE(escrever_texto(caminho,
                         "{\n"
                         "  \"nome\": \"Teste\",\n"
                         "  \"tick\": 2,\n"
                         "  \"palavras\": 8,\n"
                         "  \"conceitos\": 3,\n"
                         "  \"relacoes\": 1,\n"
                         "  \"episodios\": 2,\n"
                         "  \"fatos\": 3,\n"
                         "  \"padroes\": 0\n"
                         "}\n") == 1);
    brain_destroy(b);

    /* O checkpoint v1 carrega seus fatos de quatro campos como Unknown;
     * a consulta estrita de capital não promove país/cidade por contexto. */
    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 == NULL) {
        remover_diretorio_teste(dir);
        return;
    }
    TESTE(brain_load(b2, dir) == 1);
    TESTE(lexicon_contains(b2->lexicon, "cachorro") == 1);
    TESTE(lexicon_contains(b2->lexicon, "capital") == 1);
    TESTE(semmem_fact_confidence(b2->semmem, "capital", "é", "paris") >= 0.9f);
    TESTE(episodic_count(b2->episodic) >= 2);
    TESTE(strcmp(b2->name, "Teste") == 0);
    TESTE(b2->tick == 2);
    soube = brain_respond(b2, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(semmem_entity_type(b2->semmem, "frança") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(b2->semmem, "paris") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(strstr(resposta, "paris") == NULL);
    TESTE(gaps_get(b2->gaps, 0) != NULL &&
          gaps_get(b2->gaps, 0)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);
    brain_destroy(b2);
    remover_diretorio_teste(dir);
}

/* ---------- Latencia de parede: 300 respostas com 1.304 episodios ---------- */

static void teste_desempenho(void)
{
    enum { NUM_AMOSTRAS = 300, NUM_EPISODIOS = 1304 };
    static const char *perguntas[] = {
        "qual é a capital da frança?",
        "oi tudo bem",
        "faça o need for speed em 3d"
    };
    Brain *b = brain_create("Teste");
    char resposta[1024];
    char frase[256];
    int i = 0;
    int r = 0;
    int q = 0;
    int relogio_ok = 1;
    unsigned int episodios_base = 0;
    size_t amostras = 0;
    size_t indice_p95 = 0;
    double latencias_ms[NUM_AMOSTRAS];
    double inicio = 0.0;
    double fim = 0.0;
    double soma_ms = 0.0;
    double media_ms = 0.0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    for (i = 0; i < 1300; i++) {
        snprintf(frase, sizeof frase,
                 "O item %d é um exemplo de teste número %d.", i, i);
        brain_learn_text(b, frase, 0);
    }
    brain_learn_text(b, "França é um país", 1);
    brain_learn_text(b, "Paris é uma cidade", 1);
    brain_learn_text(b, "A capital da França é Paris", 1);
    brain_learn_text(b, "Assistente: Tudo bem, obrigado.", 0);
    episodios_base = episodic_count(b->episodic);
    TESTE(episodios_base == NUM_EPISODIOS);
    if (episodios_base != NUM_EPISODIOS) {
        brain_destroy(b);
        return;
    }
    /* Aquece uma vez cada caso; remove o episódio de conversa para que
     * todas as medições continuem usando o mesmo conjunto de 1.304. */
    for (q = 0; q < 3; q++) {
        brain_respond(b, perguntas[q], resposta, sizeof resposta);
        restaurar_episodios(b, episodios_base);
    }
    for (r = 0; r < 100; r++) {
        for (q = 0; q < 3; q++) {
            inicio = tempo_monotonico_ms();
            brain_respond(b, perguntas[q], resposta, sizeof resposta);
            fim = tempo_monotonico_ms();
            if (inicio < 0.0 || fim < inicio) {
                relogio_ok = 0;
            } else {
                latencias_ms[amostras++] = fim - inicio;
            }
            restaurar_episodios(b, episodios_base);
        }
    }
    TESTE(relogio_ok && amostras == NUM_AMOSTRAS);
    TESTE(episodic_count(b->episodic) == episodios_base);
    if (amostras > 0) {
        for (i = 0; (size_t)i < amostras; i++) {
            soma_ms += latencias_ms[i];
        }
        media_ms = soma_ms / (double)amostras;
        qsort(latencias_ms, amostras, sizeof latencias_ms[0],
              comparar_latencias);
        indice_p95 = (amostras * 95u + 99u) / 100u - 1u;
        printf("  latencia de parede (CLOCK_MONOTONIC): media %.3f ms/resposta, "
               "p95 %.3f ms, max %.3f ms; %zu amostras, %u episodios fixos\n",
               media_ms, latencias_ms[indice_p95],
               latencias_ms[amostras - 1], amostras,
               episodic_count(b->episodic));
        /* Orçamento de regressão: média abaixo de 20 ms por resposta. */
        TESTE(media_ms < 20.0);
    }
    /* E continua respondendo certo com a memoria cheia. */
    TESTE(brain_respond(b, "qual é a capital da frança?", resposta,
                        sizeof resposta) == 1);
    TESTE(contem_ci(resposta, "capital da frança é paris") != 0);
    brain_destroy(b);
}

int main(void)
{
    teste_melhor_lembranca();
    teste_limiar_relevancia();
    teste_inferencia_categoria();
    teste_confianca_zero_nao_responde();
    teste_relacao_de_direta();
    teste_identidade();
    teste_saudacoes();
    teste_fallback_conversacional_seguro();
    teste_checkpoint_v1();
    teste_desempenho();
    printf("\nrespostas: %u passaram, %u falharam\n", testes_passaram,
           testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
