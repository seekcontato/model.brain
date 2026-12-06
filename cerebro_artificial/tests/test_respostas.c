/* test_respostas.c - Testes das respostas melhoradas: melhor lembranca
 * como GUIA da geracao (uma frase so, sem despejar tudo), limiar de
 * relevancia, identidade, saudacoes, compatibilidade com checkpoint
 * v1 (formato antigo) e desempenho da busca com ~1000 episodios.
 * Na 1.2.0 o cerebro responde como modelo autorregressivo: a
 * resposta e GERADA ("Capital da frança é paris.", com maiuscula
 * inicial), nao a lembranca em minusculas — por isso as checagens
 * de conteudo sao insensiveis a maiusculas (contem_ci).
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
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

/* 1 se texto contem agulha (minuscula), ignorando maiusculas e
 * minusculas. A resposta gerada comeca com maiuscula ("Capital da
 * frança é paris."), a lembranca era toda minuscula. */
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
        "networks.bin", "vocabulary.txt", "facts.txt", "episodes.txt",
        "concepts.txt", "relations.txt", "brain.json", NULL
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
     * Na 1.2.0 a resposta e GERADA ("Capital da frança é paris."),
     * guiada pela lembranca — o conteudo continua o mesmo. */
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

/* ---------- Limiar de relevancia: sem relacao -> "nao sei" ---------- */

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
    /* Pedido sem relacao com o treino: antes trazia "estude em blocos
     * curtos" e "o cafe e uma bebida"; agora admite que nao sabe. */
    soube = brain_respond(b, "faça o need for speed em 3d tipo saindo a cara de jogo em html multiplataforma uma cidades gigante",
                          resposta, sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(strstr(resposta, "Estude em blocos") == NULL);
    TESTE(strstr(resposta, "café é uma bebida") == NULL);
    /* Pergunta sobre algo que nao foi ensinado tambem nao sabe. */
    soube = brain_respond(b, "qual é a capital do japão?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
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

    /* O formato do checkpoint nao mudou: versao 1 do networks.bin. */
    TESTE(NEURAL_STORAGE_VERSION == 1);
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

    /* networks.bin e vocabulary.txt no formato v1 (mesmas funcoes de
     * sempre); os demais arquivos escritos a mao no formato de texto
     * documentado do checkpoint v1. */
    snprintf(caminho, sizeof caminho, "%.1000s/networks.bin", dir);
    TESTE(neural_storage_save(b->linguistic->networks[0], caminho) == 1);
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

    /* A versao nova carrega o checkpoint v1: lexico, fatos, episodios,
     * nome e tick voltam, e o cerebro responde sobre o que aprendeu. */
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
    TESTE(soube == 1);
    TESTE(contem_ci(resposta, "capital da frança é paris") != 0);
    brain_destroy(b2);
    remover_diretorio_teste(dir);
}

/* ---------- Desempenho: resposta rapida com ~1000 episodios ---------- */

static void teste_desempenho(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    char frase[256];
    int i = 0;
    int r = 0;
    clock_t inicio = 0;
    clock_t fim = 0;
    double media_ms = 0.0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    for (i = 0; i < 1000; i++) {
        snprintf(frase, sizeof frase,
                 "O item %d é um exemplo de teste número %d.", i, i);
        brain_learn_text(b, frase, 0);
    }
    brain_learn_text(b, "A capital da França é Paris", 1);
    brain_learn_text(b, "Assistente: Tudo bem, obrigado.", 0);
    TESTE(episodic_count(b->episodic) >= 1000);
    inicio = clock();
    for (r = 0; r < 100; r++) {
        brain_respond(b, "qual é a capital da frança?", resposta,
                      sizeof resposta);
        brain_respond(b, "oi tudo bem", resposta, sizeof resposta);
        brain_respond(b, "faça o need for speed em 3d", resposta,
                      sizeof resposta);
    }
    fim = clock();
    media_ms = (double)(fim - inicio) * 1000.0 / (double)CLOCKS_PER_SEC / 300.0;
    printf("  desempenho: media de %.3f ms/resposta com %u episodios\n",
           media_ms, episodic_count(b->episodic));
    /* Limite folgado (o telefone e mais lento que a VM): a busca em
     * uma passada nao pode passar de 20 ms por resposta em media. */
    TESTE(media_ms < 20.0);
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
    teste_identidade();
    teste_saudacoes();
    teste_checkpoint_v1();
    teste_desempenho();
    printf("\nrespostas: %u passaram, %u falharam\n", testes_passaram,
           testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
