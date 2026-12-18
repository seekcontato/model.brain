/* test_autoregressivo.c - Testes da versao 1.2.0: o cerebro responde
 * como modelo autorregressivo de verdade.
 * Cobre: extrair_fato com objeto completo + reparo do fato
 * malformado no load do checkpoint v1; autorregressivo primeiro
 * (a resposta e gerada, com a memoria como guia); trigrama com
 * backoff (desempata "o gato dorme" de "o cachorro dorme"); raiz
 * da palavra e abreviacoes ("como vc funcionar" acha "funciona").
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
#include "language/morphology.h"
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

/* Monta um caminho de teste: $TMPDIR/<nome> quando existir, senao
 * ./<nome> no diretorio atual (mesmo padrao dos outros testes). */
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

/* ---------- extrair_fato: objeto completo ---------- */

static void teste_extrair_fato_objeto_completo(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Funcionar é processar palavras para gerar respostas.",
                     1);
    /* O fato guarda a frase-objeto completa, nao so a ultima palavra. */
    TESTE(semmem_fact_confidence(b->semmem, "funcionar", "é",
                                 "processar palavras para gerar respostas") >=
          0.9f);
    TESTE(semmem_fact_confidence(b->semmem, "funcionar", "é", "respostas") <
          0.0f);
    /* E a pergunta nao responde mais "funcionar é respostas.". */
    soube = brain_respond(b, "como você funciona?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "processar") != NULL);
    TESTE(strstr(resposta, "funcionar é respostas") == NULL);
    /* Fato curto continua igual: "capital é paris". */
    brain_learn_text(b, "A capital da França é Paris", 1);
    TESTE(semmem_fact_confidence(b->semmem, "capital", "é", "paris") >=
          0.9f);
    brain_destroy(b);
}

/* ---------- Reparo do fato malformado no load ---------- */

static void teste_reparo_fato_malformado(void)
{
    char dir[1024];
    char caminho[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    char resposta[1024];
    int soube = 0;

    TESTE(NEURAL_STORAGE_VERSION == 2);
    TESTE(NEURAL_STORAGE_LEGACY_VERSION == 1);
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    caminho_teste(dir, sizeof dir, "cerebro_teste_reparo_fato");
    remover_diretorio_teste(dir);
    if (mkdir(dir, 0755) != 0) {
        TESTE(0); /* nao conseguiu criar o diretorio de teste */
        brain_destroy(b);
        return;
    }
    /* Aprende as frases para gerar networks.bin como fixture v1 real e
     * vocabulary.txt; os fatos serao escritos a mao, com o bug antigo. */
    brain_learn_text(b, "Funcionar é processar palavras para gerar respostas.",
                     1);
    brain_learn_text(b, "A capital da França é Paris", 1);
    brain_tick(b);
    brain_tick(b);
    snprintf(caminho, sizeof caminho, "%.1000s/networks.bin", dir);
    TESTE(test_write_legacy_network_v1(b->linguistic->networks[0],
                                       caminho) == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/vocabulary.txt", dir);
    TESTE(vocabulary_storage_save(b->lexicon, caminho) == 1);
    /* facts.txt com o fato MALFORMADO da versao antiga: so a ultima
     * palavra como objeto. */
    snprintf(caminho, sizeof caminho, "%.1000s/facts.txt", dir);
    TESTE(escrever_texto(caminho,
                         "funcionar|é|respostas|0.900\n"
                         "capital|é|paris|0.900\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/episodes.txt", dir);
    TESTE(escrever_texto(caminho,
                         "2|0.900|Aprendeu: Funcionar é processar palavras para gerar respostas.\n"
                         "1|0.900|Aprendeu: A capital da França é Paris\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/concepts.txt", dir);
    TESTE(escrever_texto(caminho, "funcionar\ncapital\nparis\n") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/relations.txt", dir);
    TESTE(escrever_texto(caminho, "") == 1);
    snprintf(caminho, sizeof caminho, "%.1000s/brain.json", dir);
    TESTE(escrever_texto(caminho,
                         "{\n"
                         "  \"nome\": \"Teste\",\n"
                         "  \"tick\": 2,\n"
                         "  \"palavras\": 12,\n"
                         "  \"conceitos\": 3,\n"
                         "  \"relacoes\": 0,\n"
                         "  \"episodios\": 2,\n"
                         "  \"fatos\": 2,\n"
                         "  \"padroes\": 0\n"
                         "}\n") == 1);
    brain_destroy(b);

    /* Ao carregar, o fato malformado e reparado do episodio. */
    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 == NULL) {
        remover_diretorio_teste(dir);
        return;
    }
    TESTE(brain_load(b2, dir) == 1);
    TESTE(semmem_fact_confidence(b2->semmem, "funcionar", "é",
                                 "processar palavras para gerar respostas") >=
          0.9f);
    TESTE(semmem_fact_confidence(b2->semmem, "funcionar", "é", "respostas") <
          0.0f);
    /* Fato legitimo de uma palavra nao muda. */
    TESTE(semmem_fact_confidence(b2->semmem, "capital", "é", "paris") >=
          0.9f);
    /* E a pergunta passa a responder certo, pela geracao. */
    soube = brain_respond(b2, "como vc funcionar", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "processar") != NULL);
    TESTE(strstr(resposta, "funcionar é respostas") == NULL);
    TESTE(resposta[0] == 'F'); /* gerada, nao a copia da lembranca */
    brain_destroy(b2);
    remover_diretorio_teste(dir);
}

/* ---------- Trigrama com backoff ---------- */

static void teste_trigrama(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char resposta[1024];
    char proximas[4][64];
    float probs[4];
    int gerou = 0;
    int n = 0;

    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar, "o gato dorme no sofá");
    autoreg_train_text(ar, "o cachorro dorme na cama");
    TESTE(autoreg_pair_count(ar) > 0);
    TESTE(autoreg_triple_count(ar) > 0);
    /* O bigrama "dorme" empataria "no" e "na" (1 vez cada); o
     * trigrama (cachorro, dorme) so viu "na" e (gato, dorme) so
     * viu "no". */
    n = autoreg_predict_next2(ar, "cachorro", "dorme", proximas, probs, 1);
    TESTE(n == 1);
    TESTE(strcmp(proximas[0], "na") == 0);
    n = autoreg_predict_next2(ar, "gato", "dorme", proximas, probs, 1);
    TESTE(n == 1);
    TESTE(strcmp(proximas[0], "no") == 0);
    /* Backoff: trigrama nunca visto cai para o bigrama. */
    n = autoreg_predict_next2(ar, "palavra_nunca_vista", "dorme",
                              proximas, probs, 1);
    TESTE(n == 1);
    TESTE(strcmp(proximas[0], "no") == 0 ||
          strcmp(proximas[0], "na") == 0);
    n = autoreg_predict_next2(ar, NULL, "dorme", proximas, probs, 1);
    TESTE(n == 1);
    /* Trigrama puro (sem backoff): 0 quando o par nunca foi visto
     * junto — a geracao usa ele a partir do segundo passo. */
    n = autoreg_predict_trigram(ar, "palavra_nunca_vista", "dorme",
                                proximas, probs, 1);
    TESTE(n == 0);
    n = autoreg_predict_trigram(ar, "cachorro", "dorme", proximas,
                                probs, 1);
    TESTE(n == 1);
    TESTE(strcmp(proximas[0], "na") == 0);
    /* A geracao escolhe a continuacao certa para cada um. */
    gerou = geracao_responder(ar, "onde o cachorro dorme?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "na cama") != NULL);
    TESTE(strstr(resposta, "no sofá") == NULL);
    gerou = geracao_responder(ar, "onde o gato dorme?", resposta,
                              sizeof resposta);
    TESTE(gerou == 1);
    TESTE(strstr(resposta, "no sofá") != NULL);
    TESTE(strstr(resposta, "na cama") == NULL);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* Trechos separados por pontuacao ou quebra de linha nunca formam
 * transicoes autorregressivas entre o fim e o inicio de frases. */
static void teste_limites_de_frase(void)
{
    Lexicon *lex = lexicon_create();
    AutoReg *ar = NULL;
    char proximas[4][64];
    float probs[4];
    int n = 0;

    TESTE(lex != NULL);
    if (lex == NULL) {
        return;
    }
    ar = autoreg_create(lex);
    TESTE(ar != NULL);
    if (ar == NULL) {
        lexicon_destroy(lex);
        return;
    }
    autoreg_train_text(ar,
                       "o gato dorme. o cachorro corre? "
                       "a ave voa; o peixe nada\n o rio corre");

    /* As transicoes dentro de cada frase continuam aprendidas. */
    n = autoreg_predict_next(ar, "gato", proximas, probs, 4);
    TESTE(n == 1 && strcmp(proximas[0], "dorme") == 0);
    n = autoreg_predict_trigram(ar, "o", "cachorro", proximas, probs, 4);
    TESTE(n == 1 && strcmp(proximas[0], "corre") == 0);

    /* Ponto e interrogacao nao ligam o fim de uma frase ao inicio da
     * proxima, nem no bigrama nem no trigrama. */
    n = autoreg_predict_next(ar, "dorme", proximas, probs, 4);
    TESTE(n == 0);
    n = autoreg_predict_trigram(ar, "gato", "dorme", proximas, probs, 4);
    TESTE(n == 0);
    n = autoreg_predict_next(ar, "corre", proximas, probs, 4);
    TESTE(n == 0);

    /* Ponto e virgula e quebra de linha tambem fecham a sequencia. */
    n = autoreg_predict_next(ar, "voa", proximas, probs, 4);
    TESTE(n == 0);
    n = autoreg_predict_next(ar, "nada", proximas, probs, 4);
    TESTE(n == 0);

    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

/* ---------- Raiz da palavra e abreviacoes ---------- */

static void teste_radical_abreviacoes(void)
{
    char expandida[256];
    char texto_longo[1025];
    char saida_longa[1024];

    TESTE(morph_mesmo_radical("funcionar", "funciona") == 1);
    TESTE(morph_mesmo_radical("funciono", "funcionar") == 1);
    TESTE(morph_mesmo_radical("gatos", "gato") == 1);
    TESTE(morph_mesmo_radical("dormem", "dorme") == 1);
    TESTE(morph_mesmo_radical("dormir", "dorme") == 1);
    TESTE(morph_mesmo_radical("cantando", "cantar") == 1);
    TESTE(morph_mesmo_radical("capital", "capital") == 1);
    /* Palavras curtas nao sao normalizadas nem colapsadas. */
    TESTE(morph_mesmo_radical("o", "é") == 0);
    TESTE(morph_mesmo_radical("eu", "tu") == 0);
    TESTE(morph_mesmo_radical("sol", "lua") == 0);
    /* Radicais diferentes nao casam. */
    TESTE(morph_mesmo_radical("casa", "mesa") == 0);
    TESTE(morph_mesmo_radical("gato", "cachorro") == 0);
    /* Palavra de funcao nao casa por radical: "come" (verbo) e
     * "como" (pergunta) tem o mesmo radical "com", e "para"
     * (preposicao) e "parar" tem o mesmo radical "par". Sem essa
     * trava, "o que o gato come?" casava com "Como você funciona?"
     * e gerava a resposta errada. */
    TESTE(morph_mesmo_radical("come", "como") == 0);
    TESTE(morph_mesmo_radical("comer", "como") == 0);
    TESTE(morph_mesmo_radical("para", "parar") == 0);
    /* Caudas de paradigmas diferentes nao casam, mesmo com o
     * mesmo radical: "frança" (pais) e "francês" (adjetivo de
     * origem) partilham "franc". Sem essa trava, "qual é a capital
     * da frança?" era dado como conhecido por causa de "O francês
     * é uma língua." e gerava a capital errada. */
    TESTE(morph_mesmo_radical("frança", "francês") == 0);
    TESTE(morph_mesmo_radical("frança", "francesas") == 0);
    /* Flexao legitima continua casando: plural de palavra em -e,
     * 3a pessoa do plural com o infinitivo. */
    TESTE(morph_mesmo_radical("cidades", "cidade") == 1);
    TESTE(morph_mesmo_radical("noites", "noite") == 1);
    TESTE(morph_mesmo_radical("falam", "falar") == 1);
    TESTE(morph_mesmo_radical("comem", "comer") == 1);

    morph_expandir_abreviacoes("como vc funcionar tb", expandida,
                               sizeof expandida);
    TESTE(strcmp(expandida, "como você funcionar também") == 0);
    morph_expandir_abreviacoes("obg pf", expandida, sizeof expandida);
    TESTE(strcmp(expandida, "obrigado por favor") == 0);
    morph_expandir_abreviacoes("Vc está bem?", expandida,
                               sizeof expandida);
    TESTE(strcmp(expandida, "você está bem?") == 0);
    morph_expandir_abreviacoes("hj td bem blz vlw", expandida,
                               sizeof expandida);
    TESTE(strcmp(expandida, "hoje tudo bem beleza valeu") == 0);
    /* Palavra normal passa intacta (só a abreviacao expande). */
    morph_expandir_abreviacoes("o gato dorme", expandida,
                               sizeof expandida);
    TESTE(strcmp(expandida, "o gato dorme") == 0);

    /* Se o buffer termina no primeiro byte de um acento, ele deve
     * recuar até a fronteira anterior em vez de emitir UTF-8 inválido. */
    memset(texto_longo, 'a', 1022);
    memcpy(texto_longo + 1022, "\xC3\xA9", 2);
    texto_longo[1024] = '\0';
    morph_expandir_abreviacoes(texto_longo, saida_longa,
                               sizeof saida_longa);
    TESTE(strlen(saida_longa) == 1022);
    TESTE(memcmp(saida_longa, texto_longo, 1022) == 0);
    TESTE(saida_longa[1022] == '\0');
}

/* ---------- "como vc funcionar" e "os gatos dormem" no chat ---------- */

static void teste_como_vc_funcionar(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Funcionar é processar palavras para gerar respostas.",
                     1);
    brain_learn_text(b, "Você funciona processando palavras para gerar respostas.",
                     0);
    brain_learn_text(b, "Eu processo palavras e gero respostas.", 0);
    /* "vc" expande para "você" e "funcionar" casa com "funciona"
     * pelo radical: acha o conteudo e gera a resposta. */
    soube = brain_respond(b, "como vc funcionar", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "processar") != NULL);
    TESTE(strstr(resposta, "Não sei") == NULL);
    TESTE(strstr(resposta, "funcionar é respostas") == NULL);
    brain_destroy(b);

    /* "os gatos dormem" casa com "o gato dorme" (plural e flexao). */
    b = brain_create("Teste");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "o gato dorme no sofá.", 0);
    brain_learn_text(b, "o cachorro dorme na cama.", 0);
    soube = brain_respond(b, "onde os gatos dormem?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    TESTE(strstr(resposta, "na cama") == NULL);
    brain_destroy(b);
}

/* ---------- Autorregressivo primeiro, com a memoria como guia ---------- */

static void teste_autorregressivo_primeiro(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "o gato dorme no sofá.", 0);
    brain_learn_text(b, "o cachorro come ração.", 0);
    brain_learn_text(b, "França é um país", 1);
    brain_learn_text(b, "Paris é uma cidade", 1);
    brain_learn_text(b, "A capital da França é Paris", 1);
    /* Pergunta sem lembranca forte: a resposta e GERADA com as
     * palavras aprendidas — nao e a copia literal de nenhuma
     * lembranca como resposta pronta. */
    soube = brain_respond(b, "o que o gato come?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "sofá") != NULL);
    TESTE(resposta[0] == 'G'); /* gerada ("Gato..."), nao lembranca */
    /* A consulta estrita responde com o fato aprendido porque o país
     * consultado e a cidade candidata têm tipos explícitos. */
    soube = brain_respond(b, "qual é a capital da frança?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "Paris") != NULL);
    /* Pergunta impossivel continua "nao sei" + lacuna. */
    soube = brain_respond(b, "qual é a capital do japão?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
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

/* Sem emenda de frases (1.2.0): a geracao para quando o trigrama
 * some, em vez de emendar duas frases diferentes pelo bigrama. O
 * bigrama "feijão -> é" (de "O feijão é um alimento.") emendaria
 * "Comer arroz e feijão." com "é um animal." */
static void teste_sem_emenda(void) {
    Brain *b = brain_create("Teste");
    char resposta[1024] = "";
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "Quero comer arroz e feijão.", 0);
    brain_learn_text(b, "O feijão é um alimento.", 0);
    soube = brain_respond(b, "o que comer?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strcmp(resposta, "Comer arroz e feijão.") == 0);
    TESTE(strstr(resposta, "alimento") == NULL);
    brain_destroy(b);
}

int main(void)
{
    teste_extrair_fato_objeto_completo();
    teste_reparo_fato_malformado();
    teste_trigrama();
    teste_limites_de_frase();
    teste_sem_emenda();
    teste_radical_abreviacoes();
    teste_como_vc_funcionar();
    teste_autorregressivo_primeiro();
    printf("\nautorregressivo: %u passaram, %u falharam\n",
           testes_passaram, testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
