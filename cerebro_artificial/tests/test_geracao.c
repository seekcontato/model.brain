/* test_geracao.c - Testes da resposta generativa: o cerebro compoe
 * frases com as palavras que ja aprendeu (preditor autorregressivo),
 * em vez de so lembrar ou dizer "nao sei".
 * Cobre: geracao direta com o preditor, integracao no chat (memoria
 * primeiro, geracao depois, "nao sei" por ultimo), termino da
 * geracao (maximo 20 palavras, sem repeticao 3x seguidas, sem loop),
 * o caso real "como vc pode", e geracao apos carregar um checkpoint
 * v1 (os bigramas sao reconstruidos na carga, sem mudar o formato).
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "communication/dialogue.h"
#include "core/brain.h"
#include "language/autoregressive.h"
#include "language/geracao.h"
#include "language/lexical_network.h"
#include "learning/knowledge_gap.h"
#include "storage/checkpoint.h"
#include "storage/neural_storage.h"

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

/* 1 se o byte faz parte de uma palavra (mesma regra do dialogo). */
static int eh_letra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Quantas palavras tem o texto. */
static int contar_palavras(const char *texto)
{
    int n = 0;
    int dentro = 0;
    size_t i = 0;

    for (i = 0; texto[i] != '\0'; i++) {
        if (eh_letra((unsigned char)texto[i])) {
            if (!dentro) {
                n++;
                dentro = 1;
            }
        } else {
            dentro = 0;
        }
    }
    return n;
}

/* 1 se alguma palavra aparece 3 vezes seguidas no texto. */
static int tem_repeticao_tripla(const char *texto)
{
    char palavras[32][64];
    int n = 0;
    const char *p = texto;
    int i = 0;

    while (*p != '\0' && n < 32) {
        size_t tam = 0;

        while (*p != '\0' && !eh_letra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra((unsigned char)*p) &&
               tam + 1 < sizeof palavras[0]) {
            char c = *p;

            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            palavras[n][tam++] = c;
            p++;
        }
        while (*p != '\0' && eh_letra((unsigned char)*p)) {
            p++;
        }
        palavras[n][tam] = '\0';
        n++;
    }
    for (i = 0; i + 2 < n; i++) {
        if (strcmp(palavras[i], palavras[i + 1]) == 0 &&
            strcmp(palavras[i], palavras[i + 2]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* ---------- Geracao direta com o preditor ---------- */

static void teste_geracao_direta(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char resposta[1024];
    int gerou = 0;

    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "o gato dorme no sofá");
    autoreg_train_text(ar, "o cachorro dorme na cama");
    autoreg_train_text(ar, "o gato é preto");
    autoreg_train_text(ar, "o cachorro come ração");
    TESTE(autoreg_pair_count(ar) > 0);
    /* Pergunta relacionada, sem memoria de frase pronta: gera uma
     * frase com palavras aprendidas (ex.: "sofá") e termina. */
    gerou = geracao_responder(ar, "o que o gato come?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    TESTE(contar_palavras(resposta) >= GERACAO_MIN_PALAVRAS);
    TESTE(contar_palavras(resposta) <= GERACAO_MAX_PALAVRAS);
    TESTE(tem_repeticao_tripla(resposta) == 0);
    /* A frase gerada termina com ponto final. */
    {
        size_t n = strlen(resposta);

        TESTE(n > 0 && resposta[n - 1] == '.');
    }
    /* Assunto desconhecido: "japão" nunca foi visto — nem tenta. */
    gerou = geracao_responder(ar, "qual é a capital do japão?",
                              resposta, sizeof resposta);
    TESTE(gerou == 0);
    gerou = geracao_responder(ar, "o que é um quasar?", resposta,
                              sizeof resposta);
    TESTE(gerou == 0);
    /* Pergunta vazia e preditor nulo nao quebram. */
    TESTE(geracao_responder(ar, "", resposta, sizeof resposta) == 0);
    TESTE(geracao_responder(NULL, "o que o gato come?", resposta,
                            sizeof resposta) == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* ---------- O caso real: "como vc pode" ---------- */

static void teste_como_vc_pode(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char resposta[1024];
    int gerou = 0;

    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "você pode me ajudar");
    autoreg_train_text(ar, "você pode repetir");
    /* "como vc pode" caia em "nao sei": agora "pode" vira semente e
     * compoe uma frase com palavras aprendidas. */
    gerou = geracao_responder(ar, "como vc pode", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "ajudar") != NULL ||
          strstr(resposta, "repetir") != NULL);
    TESTE(contar_palavras(resposta) <= GERACAO_MAX_PALAVRAS);
    TESTE(tem_repeticao_tripla(resposta) == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* ---------- Termino: loop e sem continuacao ---------- */

static void teste_termino(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char resposta[1024];
    int gerou = 0;
    int i = 0;

    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    /* Corpus em loop ("o gato o gato..."): o bigrama guloso
     * repetiria para sempre sem a trava de par repetido. */
    for (i = 0; i < 3; i++) {
        autoreg_train_text(ar, "o gato o gato o gato");
    }
    gerou = geracao_responder(ar, "onde está o gato?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(contar_palavras(resposta) <= GERACAO_MAX_PALAVRAS);
    TESTE(tem_repeticao_tripla(resposta) == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);

    /* Sem continuacao: a palavra existe, mas nao tem bigrama. */
    lex = lexicon_create();
    ar = autoreg_create(lex);
    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "gato");
    TESTE(autoreg_pair_count(ar) == 0);
    gerou = geracao_responder(ar, "onde está o gato?", resposta,
                              sizeof resposta);
    TESTE(gerou == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* ---------- Integracao no chat: memoria, geracao, "nao sei" ---------- */

static void ensinar_chat(Brain *b)
{
    brain_learn_text(b, "o gato dorme no sofá.", 0);
    brain_learn_text(b, "o cachorro come ração.", 0);
    brain_learn_text(b, "A capital da França é Paris", 1);
}

static void teste_geracao_no_chat(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    ensinar_chat(b);
    /* Sem memoria forte, mas com palavras conhecidas: gera. */
    soube = brain_respond(b, "o que o gato come?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    TESTE(strstr(resposta, "Não sei") == NULL);
    TESTE(contar_palavras(resposta) <= GERACAO_MAX_PALAVRAS);
    TESTE(tem_repeticao_tripla(resposta) == 0);
    /* Memoria forte continua vencendo: fato respondido pela
     * lembranca, nao pela geracao. */
    soube = brain_respond(b, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "capital da frança é paris") != NULL);
    /* Assunto desconhecido continua "nao sei" + lacuna. */
    soube = brain_respond(b, "qual é a capital do japão?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(gaps_count(b->gaps) >= 1);
    /* Regressao: identidade e saudacao nao passam pela geracao. */
    soube = brain_respond(b, "quem te criou?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Sergio") != NULL);
    soube = brain_respond(b, "oi", resposta, sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    brain_destroy(b);
}

/* ---------- Checkpoint v1: geracao apos carregar ---------- */

/* Monta um caminho de teste: $TMPDIR/<nome> quando existir, senao
 * ./<nome> no diretorio atual (mesmo padrao do test_respostas). */
static void caminho_teste(char *dst, size_t dst_size, const char *nome)
{
    const char *tmp = getenv("TMPDIR");

    if (tmp != NULL && tmp[0] != '\0') {
        snprintf(dst, dst_size, "%s/%s", tmp, nome);
    } else {
        snprintf(dst, dst_size, "./%s", nome);
    }
}

/* Remove os arquivos de um checkpoint de teste e o diretorio. */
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

static void teste_geracao_checkpoint(void)
{
    char dir[1024];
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
    caminho_teste(dir, sizeof dir, "cerebro_teste_geracao_ckpt");
    remover_diretorio_teste(dir);
    ensinar_chat(b);
    TESTE(brain_save(b, dir) == 1);
    brain_destroy(b);

    /* Carrega o checkpoint v1 num cerebro novo: os bigramas nao
     * estao salvos no arquivo, mas sao reconstruidos na carga a
     * partir dos episodios e fatos — a geracao funciona. */
    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 == NULL) {
        remover_diretorio_teste(dir);
        return;
    }
    TESTE(brain_load(b2, dir) == 1);
    soube = brain_respond(b2, "o que o gato come?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    /* A geracao reconstruiu os bigramas na primeira resposta que
     * precisou do preditor (o checkpoint nao os salva). */
    TESTE(autoreg_pair_count(b2->autoreg) > 0);
    /* E a memoria continua respondendo depois da carga. */
    soube = brain_respond(b2, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "capital da frança é paris") != NULL);
    brain_destroy(b2);
    remover_diretorio_teste(dir);
}

int main(void)
{
    teste_geracao_direta();
    teste_como_vc_pode();
    teste_termino();
    teste_geracao_no_chat();
    teste_geracao_checkpoint();
    printf("\ngeração: %u passaram, %u falharam\n", testes_passaram,
           testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
