/* geracao.c - Resposta generativa: compor frases com as palavras
 * que o cerebro ja aprendeu.
 *
 * Ordem das sementes: palavras de conteudo da pergunta, da ultima
 * para a primeira (o topico costuma estar no fim da pergunta), e
 * depois as demais palavras conhecidas, tambem de tras para frente.
 * A primeira semente que gerar uma frase valida vence.
 *
 * Paradas da geracao (alem do limite de 20 palavras): sem
 * continuacao conhecida, confianca da previsao abaixo do minimo,
 * par (anterior -> proxima) repetido (ciclo: "o gato o gato...") ou
 * a mesma palavra 3 vezes seguidas. Sem essas travas o bigrama
 * guloso entraria em loop infinito.
 *
 * Trava de assunto desconhecido: se a pergunta tem uma palavra de
 * conteudo que o cerebro nunca viu, o topico e desconhecido e
 * nenhuma semente conhecida compoe uma resposta sobre ele — "qual
 * e a capital do japao?" nao pode virar "capital e paris" so porque
 * "capital" e conhecido. Nesse caso a geracao nem tenta.
 * Em pt-BR. */
#include "language/geracao.h"

#include "language/lexical_network.h"

#include <stdio.h>
#include <string.h>

/* Palavras que nao dizem nada sozinhas na hora de escolher a
 * semente: artigos, preposicoes, pronomes, palavras de pergunta e
 * verbos auxiliares (ser, estar, ter, haver, ir, vir). Verbos
 * lexicais (poder, fazer, saber...) NAO estao aqui: eles podem ser
 * o topico da pergunta ("como vc pode" usa "pode" de semente). */
static int eh_stopword_geracao(const char *palavra)
{
    static const char *lista[] = {
        "o", "a", "os", "as", "um", "uma", "uns", "umas",
        "de", "do", "da", "dos", "das", "em", "no", "na", "nos",
        "nas", "por", "pelo", "pela", "pelos", "pelas", "com",
        "sem", "para", "pra", "ao", "aos", "num", "numa", "nuns",
        "numas",
        "que", "se", "e", "ou", "mas", "nem", "porém", "pois",
        "porque",
        "eu", "você", "vc", "tu", "ele", "ela", "eles", "elas",
        "me", "te", "lhe", "nos", "vos", "seu", "sua", "seus",
        "suas", "meu", "minha", "meus", "minhas", "teu", "tua",
        "teus", "tuas", "nosso", "nossa", "nossos", "nossas",
        "dele", "dela", "deles", "delas",
        "isto", "isso", "esse", "essa", "este", "esta", "aquele",
        "aquela", "aquilo", "desse", "dessa", "deste", "desta",
        "daquele", "daquela", "nesse", "nessa", "neste", "nesta",
        "naquele", "naquela",
        "quem", "qual", "quais", "onde", "quando", "como",
        "quanto", "quantos", "quantas",
        "já", "não", "sim", "nunca", "sempre",
        "ser", "sou", "és", "é", "somos", "são", "era", "eram",
        "foi", "foram", "seja", "sendo",
        "estar", "estou", "está", "estamos", "estão", "estava",
        "estavam", "esteja",
        "ter", "tenho", "tem", "têm", "tinha", "tinham",
        "haver", "há",
        "ir", "vou", "vai", "vamos", "vão", "ia",
        "vir", "venho", "vem",
        "sobre", "entre", "até", "lá", "cá", "aí", "então",
        "também", "só", "ainda", "agora", "hoje", "ontem",
        "depois", "antes", "cada", "todo", "toda", "todos",
        "todas", "outro", "outra", "mesmo", "mesma", "nada",
        "ninguém", "alguém", "algo", "tanto",
        NULL
    };
    int i = 0;

    for (i = 0; lista[i] != NULL; i++) {
        if (strcmp(palavra, lista[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Quantidade de caracteres (codepoints UTF-8) da palavra. */
static int tamanho_palavra(const char *palavra)
{
    int n = 0;
    size_t i = 0;

    while (palavra[i] != '\0') {
        if (((unsigned char)palavra[i] & 0xC0) != 0x80) {
            n++;
        }
        i++;
    }
    return n;
}

/* 1 se a palavra tem conteudo para ser semente: 3+ caracteres e
 * nao e stopword. */
static int eh_palavra_conteudo(const char *palavra)
{
    return tamanho_palavra(palavra) >= 3 &&
           !eh_stopword_geracao(palavra);
}

/* 1 se o par (anterior -> proxima) ja apareceu na frase que esta
 * sendo gerada (ciclo). */
static int par_repetido(char pares[][2][64], int n_pares,
                        const char *anterior, const char *proxima)
{
    int i = 0;

    for (i = 0; i < n_pares; i++) {
        if (strcmp(pares[i][0], anterior) == 0 &&
            strcmp(pares[i][1], proxima) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Gera uma frase a partir de uma semente. Devolve 1 e escreve a
 * frase em out se gerou ao menos GERACAO_MIN_PALAVRAS palavras;
 * 0 se a semente nao tem continuacao util. */
static int gerar_de_semente(AutoReg *ar, const char *semente,
                            char *out, size_t out_size)
{
    char atual[64];
    char palavras[GERACAO_MAX_PALAVRAS][64];
    char pares[GERACAO_MAX_PALAVRAS][2][64];
    int n_pares = 0;
    int n = 0;
    size_t usado = 0;
    int i = 0;

    snprintf(atual, sizeof atual, "%s", semente);
    snprintf(palavras[0], sizeof palavras[0], "%s", semente);
    n = 1;
    while (n < GERACAO_MAX_PALAVRAS) {
        char proximas[1][64];
        float probs[1];
        int achou = 0;

        achou = autoreg_predict_next(ar, atual, proximas, probs, 1);
        if (achou <= 0) {
            break; /* sem continuacao conhecida */
        }
        if (probs[0] < GERACAO_CONFIANCA_MIN) {
            break; /* previsao difusa demais */
        }
        /* Mesma palavra 3 vezes seguidas: para antes da terceira. */
        if (n >= 2 && strcmp(proximas[0], palavras[n - 1]) == 0 &&
            strcmp(proximas[0], palavras[n - 2]) == 0) {
            break;
        }
        /* Ciclo: o par (atual -> proxima) ja apareceu na frase. */
        if (par_repetido(pares, n_pares, atual, proximas[0])) {
            break;
        }
        snprintf(pares[n_pares][0], sizeof pares[n_pares][0], "%s",
                 atual);
        snprintf(pares[n_pares][1], sizeof pares[n_pares][1], "%s",
                 proximas[0]);
        n_pares++;
        snprintf(palavras[n], sizeof palavras[n], "%s", proximas[0]);
        snprintf(atual, sizeof atual, "%s", proximas[0]);
        n++;
    }
    if (n < GERACAO_MIN_PALAVRAS) {
        return 0;
    }
    /* Monta a frase: palavras separadas por espaco, primeira letra
     * maiuscula, ponto final. */
    out[0] = '\0';
    usado = 0;
    for (i = 0; i < n; i++) {
        size_t tam = strlen(palavras[i]);

        if (i > 0 && usado + 1 < out_size) {
            out[usado++] = ' ';
            out[usado] = '\0';
        }
        if (usado + tam + 1 < out_size) {
            memcpy(out + usado, palavras[i], tam);
            usado += tam;
            out[usado] = '\0';
        }
    }
    if (usado > 0 && out[0] >= 'a' && out[0] <= 'z') {
        out[0] = (char)(out[0] - 'a' + 'A');
    }
    if (usado > 0 && usado + 1 < out_size &&
        out[usado - 1] != '.' && out[usado - 1] != '!' &&
        out[usado - 1] != '?') {
        out[usado++] = '.';
        out[usado] = '\0';
    }
    return 1;
}

int geracao_responder(AutoReg *ar, const char *pergunta,
                      char *out, size_t out_size)
{
    char palavras[64][64];
    int n_palavras = 0;
    int i = 0;

    if (out == NULL || out_size == 0) {
        return 0;
    }
    out[0] = '\0';
    if (ar == NULL || ar->lex == NULL || pergunta == NULL ||
        pergunta[0] == '\0') {
        return 0;
    }
    /* Mesma tokenizacao do treino (minusculas, com acentos). */
    n_palavras = autoreg_dividir_palavras(pergunta, palavras, 64);
    if (n_palavras == 0) {
        return 0;
    }
    /* Trava de assunto desconhecido: palavra de conteudo que o
     * cerebro nunca viu significa topico desconhecido. */
    for (i = 0; i < n_palavras; i++) {
        if (eh_palavra_conteudo(palavras[i]) &&
            lexicon_find(ar->lex, palavras[i]) == NULL) {
            return 0;
        }
    }
    /* Sementes de conteudo, da ultima para a primeira. */
    for (i = n_palavras - 1; i >= 0; i--) {
        if (!eh_palavra_conteudo(palavras[i])) {
            continue;
        }
        if (gerar_de_semente(ar, palavras[i], out, out_size)) {
            return 1;
        }
    }
    /* Sementes restantes (palavras conhecidas, ex.: "pode" em
     * "como vc pode"). */
    for (i = n_palavras - 1; i >= 0; i--) {
        if (eh_palavra_conteudo(palavras[i])) {
            continue;
        }
        if (lexicon_find(ar->lex, palavras[i]) == NULL) {
            continue;
        }
        if (gerar_de_semente(ar, palavras[i], out, out_size)) {
            return 1;
        }
    }
    out[0] = '\0';
    return 0;
}
