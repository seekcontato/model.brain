/* test_geracao.c - Testes da resposta generativa: o cerebro compoe
 * frases com as palavras que ja aprendeu (preditor autorregressivo),
 * em vez de so lembrar ou dizer "nao sei".
 * Cobre: geracao direta com o preditor, integracao no chat
 * (AUTORREGRESSIVO PRIMEIRO na 1.2.0: perguntas comuns usam a
 * memoria como guia; o template estrito de capital exige Country/City
 * explícitos e retorna o fato aprendido; "nao sei" por ultimo),
 * termino da geracao (maximo 20
 * palavras, sem repeticao 3x seguidas, sem loop), corte do fim (a
 * frase nunca termina numa palavra de funcao), multiplas sementes
 * (vence a frase valida mais longa; em empate, a de maior
 * confianca media), o caso real "como vc pode", e geracao apos
 * carregar um checkpoint v2 (os bigramas sao reconstruidos na
 * carga, sem serializacao propria).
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

/* ---------- Token no limite do buffer: 63 bytes mais NUL ---------- */

static void teste_palavra_no_limite(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char semente[64];
    char texto[128];
    char resposta[1024] = "";
    int gerou = 0;

    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    memset(semente, 'x', sizeof semente - 1);
    semente[sizeof semente - 1] = '\0';
    snprintf(texto, sizeof texto, "%s aprende bem", semente);
    autoreg_train_text(ar, texto);
    gerou = geracao_responder(ar, semente, resposta, sizeof resposta);
    TESTE(gerou == 1);
    if (gerou == 1) {
        TESTE(strlen(resposta) > 63);
        TESTE(resposta[0] == 'X');
        TESTE(memcmp(resposta + 1, semente + 1, 62) == 0);
        TESTE(resposta[63] == ' ');
        TESTE(strstr(resposta, "aprende bem") != NULL);
    }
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

/* ---------- Corte do fim: nunca terminar em palavra de funcao ---------- */

/* 1 se a ultima palavra do texto e uma palavra de funcao (a mesma
 * lista do corte em geracao.c). */
static int termina_com_palavra_funcao(const char *texto)
{
    static const char *lista[] = {
        "e", "de", "do", "da", "o", "a", "os", "as", "um", "uma",
        "para", "com", "que", "em", "se", "me", "te", "no", "na",
        "por", "ao", "à", "ou", "mas", "como",
        NULL
    };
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
    if (n == 0) {
        return 0;
    }
    for (i = 0; lista[i] != NULL; i++) {
        if (strcmp(palavras[n - 1], lista[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static void teste_corte_palavra_funcao(void)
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
    /* A cadeia gulosa termina em "de" e em "e": o corte volta ate a
     * ultima palavra de conteudo. */
    autoreg_train_text(ar, "o gato dorme no sofá de");
    autoreg_train_text(ar, "o gato come ração e");
    /* Sementes de "o que o gato come?": "come" leva a "come ração
     * e", que corta para 2 palavras (invalido); "gato" leva a
     * "gato dorme no sofá de", que corta para 4 palavras. */
    gerou = geracao_responder(ar, "o que o gato come?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    TESTE(termina_com_palavra_funcao(resposta) == 0);
    TESTE(contar_palavras(resposta) == 4);
    TESTE(tem_repeticao_tripla(resposta) == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);

    /* Cadeia que so termina em palavra de funcao: apos o corte
     * restam menos de 3 palavras — falha graciosa, "nao sei". */
    lex = lexicon_create();
    ar = autoreg_create(lex);
    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "o gato come e");
    autoreg_train_text(ar, "o cachorro corre para");
    gerou = geracao_responder(ar, "o que o gato come?", resposta,
                              sizeof resposta);
    TESTE(gerou == 0);
    gerou = geracao_responder(ar, "onde o cachorro corre?", resposta,
                              sizeof resposta);
    TESTE(gerou == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* ---------- Multiplas sementes: vence a frase valida mais longa ---------- */

static void teste_multiplas_sementes(void)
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
    /* "faz" leva a uma frase valida mas curta (3 palavras); "gato"
     * leva a uma longa (5 palavras). O codigo antigo pegava a
     * primeira valida (a curta); o novo avalia todas e escolhe a
     * mais longa. */
    autoreg_train_text(ar, "o gato caça ratos no quintal");
    autoreg_train_text(ar, "faz caretas engraçadas");
    autoreg_train_text(ar, "o gato faz caretas");
    gerou = geracao_responder(ar, "o que o gato faz?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "quintal") != NULL);
    TESTE(contar_palavras(resposta) == 5);
    TESTE(termina_com_palavra_funcao(resposta) == 0);
    autoreg_destroy(ar);
    lexicon_destroy(lex);

    /* Empate no tamanho: vence a maior confianca media. "sol" tem
     * continuacao unica (confianca 1,0); "lua" divide entre duas
     * continuacoes (confianca 0,5 cada). */
    lex = lexicon_create();
    ar = autoreg_create(lex);
    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "o sol brilha forte");
    autoreg_train_text(ar, "a lua brilha fraca");
    autoreg_train_text(ar, "a lua some cedo");
    gerou = geracao_responder(ar, "sol lua brilha", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "Sol brilha forte") != NULL);
    TESTE(contar_palavras(resposta) == 3);
    autoreg_destroy(ar);
    lexicon_destroy(lex);

    /* Sem palavra de conteudo na pergunta, nao ha semente: pronomes
     * como "voce" nao viram mais semente (puxavam cadeias sem
     * relacao com a pergunta) — cai para "nao sei". */
    lex = lexicon_create();
    ar = autoreg_create(lex);
    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "você pode me ajudar");
    gerou = geracao_responder(ar, "como você está?", resposta,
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
    brain_learn_text(b, "França é um país", 1);
    brain_learn_text(b, "Paris é uma cidade", 1);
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
    /* Pergunta factual sem evidencia correspondente nao pode usar o
     * preditor para inventar uma resposta com fatos laterais. */
    soube = brain_respond(b, "o que o gato come?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "informação suficiente") != NULL ||
          strstr(resposta, "Não sei") != NULL);
    TESTE(strstr(resposta, "sofá") == NULL);
    TESTE(strstr(resposta, "ração") == NULL);
    TESTE(gaps_count(b->gaps) >= 1);
    /* O template estrito usa o Country e o candidato City explícitos e
     * retorna o fato de capital aprendido, sem passar pela geração. */
    soube = brain_respond(b, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Paris") != NULL);
    TESTE(resposta[0] == 'A');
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

static void teste_geracao_checkpoint(void)
{
    char dir[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    char resposta[1024];
    int soube = 0;

    /* Novos checkpoints usam o formato portátil v2 de networks.bin. */
    TESTE(NEURAL_STORAGE_VERSION == 2);
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    caminho_teste(dir, sizeof dir, "cerebro_teste_geracao_ckpt");
    remover_diretorio_teste(dir);
    ensinar_chat(b);
    TESTE(brain_save(b, dir) == 1);
    brain_destroy(b);

    /* Carrega o checkpoint v2 num cerebro novo: os bigramas nao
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
    TESTE(soube == 0);
    TESTE(strstr(resposta, "sofá") == NULL);
    /* A geracao reconstruiu os bigramas na primeira resposta que
     * precisou do preditor; mesmo assim, a pergunta sem evidencia foi
     * recusada em vez de respondida por associacao lateral. */
    TESTE(autoreg_pair_count(b2->autoreg) > 0);
    /* E a memoria continua guiando a geracao depois da carga. */
    soube = brain_respond(b2, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Paris") != NULL);
    TESTE(resposta[0] == 'A');
    brain_destroy(b2);
    remover_diretorio_teste(dir);
}

int main(void)
{
    teste_geracao_direta();
    teste_palavra_no_limite();
    teste_como_vc_pode();
    teste_termino();
    teste_corte_palavra_funcao();
    teste_multiplas_sementes();
    teste_geracao_no_chat();
    teste_geracao_checkpoint();
    printf("\ngeração: %u passaram, %u falharam\n", testes_passaram,
           testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
