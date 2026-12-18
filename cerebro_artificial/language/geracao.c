/* geracao.c - Resposta generativa: compor frases com as palavras
 * que o cerebro ja aprendeu.
 *
 * Candidatos: uma frase por palavra de conteudo da pergunta. Todas
 * sao geradas e vence a frase valida mais longa (apos o corte do
 * fim); em empate, a de maior confianca media dos bigramas. A
 * ordem fixa das sementes (da ultima para a primeira: o topico
 * costuma estar no fim da pergunta) e o desempate estrito ("melhor
 * que", nunca "igual ou melhor") deixam a escolha deterministica.
 *
 * Corte do fim: a frase gerada nunca termina numa palavra de
 * funcao (conjuncao, preposicao, artigo, pronome solto). Sem o
 * corte, a geracao parava no meio do nada: "Voce pode me explicar
 * o equilibrio de ensinar e aprender e." O corte volta ate a
 * ultima palavra de conteudo; se restarem menos de 3 palavras, a
 * geracao e tratada como falha ("nao sei").
 *
 * So palavras de conteudo viram semente. Pronomes e outras
 * palavras sem conteudo NAO viram semente: a semente "voce" puxava
 * a cadeia mais forte dos datasets antigos ("voce pode me
 * explicar..."), que nada tinha a ver com a pergunta. Sem semente
 * de conteudo valida, a geracao falha e o cerebro diz "nao sei".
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
 * "capital" e conhecido. Nesse caso a geracao nem tenta. "Ver" aqui
 * inclui o radical: "funcionar" e conhecido quando "funciona" foi
 * aprendida.
 *
 * Trigrama (1.2.0): a geracao olha as DUAS palavras anteriores. O
 * primeiro passo usa o bigrama (so ha uma palavra de contexto);
 * depois, SOMENTE o trigrama: sem ele, a frase para em vez de
 * emendar duas frases diferentes ("Comer arroz e feijão é um
 * animal."). O trigrama so existe quando as duas palavras foram
 * vistas juntas numa mesma frase aprendida. Sem ele, "dorme" nao
 * distingue "o gato dorme no sofá" de "o cachorro dorme na cama".
 *
 * Guia da memoria (1.2.0): o dialogo passa a melhor lembranca como
 * guia — as palavras dela viram sementes extras. A memoria nao
 * entrega mais a resposta pronta: ela guia a geracao.
 * Em pt-BR. */
#include "language/geracao.h"

#include "language/lexical_network.h"
#include "language/morphology.h"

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

/* Palavras de funcao que nunca podem fechar uma frase gerada:
 * conjuncao, preposicao, artigo ou pronome solto no fim. */
static int eh_palavra_funcao_fim(const char *palavra)
{
    static const char *lista[] = {
        "e", "de", "do", "da", "o", "a", "os", "as", "um", "uma",
        "para", "com", "que", "em", "se", "me", "te", "no", "na",
        "por", "ao", "à", "ou", "mas", "como",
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

/* Gera a sequencia gulosa a partir de uma semente. Escreve as
 * palavras em palavras (ja com o corte do fim aplicado) e a
 * confianca media dos bigramas da frase cortada em
 * *confianca_media (a semente nao entra: sao n - 1 transicoes
 * previstas). Devolve a quantidade de palavras, ou 0 se a semente
 * nao tem continuacao util ou se apos o corte restam menos de
 * GERACAO_MIN_PALAVRAS palavras. */
static int gerar_de_semente(AutoReg *ar, const char *semente,
                            char palavras[][64], float *confianca_media)
{
    char anterior2[64];
    char atual[64];
    char pares[GERACAO_MAX_PALAVRAS][2][64];
    float probs[GERACAO_MAX_PALAVRAS];
    int n_pares = 0;
    int n = 0;
    int i = 0;

    anterior2[0] = '\0';
    snprintf(atual, sizeof atual, "%.63s", semente);
    snprintf(palavras[0], sizeof palavras[0], "%.63s", semente);
    probs[0] = 1.0f; /* a semente nao e prevista */
    n = 1;
    while (n < GERACAO_MAX_PALAVRAS) {
        char proximas[1][64];
        float p[1];
        int achou = 0;

        /* Primeiro passo: so ha uma palavra de contexto, o bigrama
         * responde. Depois: SOMENTE o trigrama — sem trigrama, a
         * frase para em vez de emendar duas frases diferentes pelo
         * bigrama ("Comer arroz e feijão é um animal."). O trigrama
         * so existe quando as duas palavras foram vistas juntas
         * numa mesma frase aprendida: ele e o sinal de que a frase
         * continua. */
        if (anterior2[0] == '\0') {
            achou = autoreg_predict_next(ar, atual, proximas, p, 1);
        } else {
            achou = autoreg_predict_trigram(ar, anterior2, atual,
                                            proximas, p, 1);
        }
        if (achou <= 0) {
            break; /* sem continuacao conhecida */
        }
        if (p[0] < GERACAO_CONFIANCA_MIN) {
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
        probs[n] = p[0];
        snprintf(anterior2, sizeof anterior2, "%s", atual);
        snprintf(atual, sizeof atual, "%s", proximas[0]);
        n++;
    }
    /* Corte do fim: volta ate a ultima palavra de conteudo. */
    while (n > 0 && eh_palavra_funcao_fim(palavras[n - 1])) {
        n--;
    }
    if (n < GERACAO_MIN_PALAVRAS) {
        return 0;
    }
    {
        float soma = 0.0f;

        for (i = 1; i < n; i++) {
            soma += probs[i];
        }
        *confianca_media = soma / (float)(n - 1);
    }
    return n;
}

/* Monta a frase: palavras separadas por espaco, primeira letra
 * maiuscula, ponto final. */
static void montar_frase(char palavras[][64], int n, char *out,
                         size_t out_size)
{
    size_t usado = 0;
    int i = 0;

    out[0] = '\0';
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
}

/* Resolve uma palavra da pergunta para uma palavra conhecida do
 * lexico, que vira semente da geracao. Primeiro a igualdade exata;
 * depois o mesmo radical ("funcionar" resolve para "funciona",
 * "gatos" para "gato", "dormem" para "dorme"). Escreve a palavra
 * do lexico em out — a resposta mostra a palavra original
 * aprendida, nunca a forma digitada. Devolve 1 se resolveu. */
static int resolver_semente(AutoReg *ar, const char *palavra,
                            char *out, size_t out_size)
{
    unsigned int i = 0;

    if (ar == NULL || ar->lex == NULL || palavra == NULL ||
        out == NULL || out_size == 0) {
        return 0;
    }
    if (lexicon_find(ar->lex, palavra) != NULL) {
        snprintf(out, out_size, "%s", palavra);
        return 1;
    }
    /* Por radical: pula palavras de funcao do lexico ("como" tem o
     * mesmo radical "com" que "come"/"comer" — resolver "come" para
     * "como" puxava a cadeia errada). */
    for (i = 0; i < ar->lex->count; i++) {
        if (eh_stopword_geracao(ar->lex->entries[i].word)) {
            continue;
        }
        if (morph_mesmo_radical(palavra, ar->lex->entries[i].word)) {
            snprintf(out, out_size, "%.63s", ar->lex->entries[i].word);
            return 1;
        }
    }
    return 0;
}

/* 1 se a semente ja esta na lista (evita gerar o mesmo candidato
 * duas vezes quando a pergunta e o guia tem a mesma palavra). */
static int semente_ja_existe(char sementes[][64], int n_sementes,
                             const char *semente)
{
    int i = 0;

    for (i = 0; i < n_sementes; i++) {
        if (strcmp(sementes[i], semente) == 0) {
            return 1;
        }
    }
    return 0;
}

int geracao_responder_guiada(AutoReg *ar, const char *pergunta,
                             const char *guia, char *out, size_t out_size)
{
    char palavras[64][64];
    int n_palavras = 0;
    char palavras_guia[64][64];
    int n_guia = 0;
    char sementes[128][64];
    int n_sementes = 0;
    char melhor[GERACAO_MAX_PALAVRAS][64];
    int melhor_n = 0;
    int melhor_sobre = 0;
    float melhor_conf = 0.0f;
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
     * cerebro nunca viu significa topico desconhecido. "Ver" inclui
     * o radical: "funcionar" e conhecido quando "funciona" foi
     * aprendida; "japão" continua desconhecido. */
    for (i = 0; i < n_palavras; i++) {
        char resolvida[64];

        if (eh_palavra_conteudo(palavras[i]) &&
            !resolver_semente(ar, palavras[i], resolvida,
                              sizeof resolvida)) {
            return 0;
        }
    }
    /* Sementes: palavras de conteudo da pergunta (da ultima para a
     * primeira: o topico costuma estar no fim), depois as da
     * melhor lembranca (guia), sem repetir. */
    for (i = n_palavras - 1; i >= 0; i--) {
        char resolvida[64];

        if (!eh_palavra_conteudo(palavras[i])) {
            continue;
        }
        if (!resolver_semente(ar, palavras[i], resolvida,
                              sizeof resolvida)) {
            continue;
        }
        if (n_sementes < 128 &&
            !semente_ja_existe(sementes, n_sementes, resolvida)) {
            snprintf(sementes[n_sementes], 64, "%s", resolvida);
            n_sementes++;
        }
    }
    if (guia != NULL && guia[0] != '\0') {
        n_guia = autoreg_dividir_palavras(guia, palavras_guia, 64);
        for (i = n_guia - 1; i >= 0; i--) {
            char resolvida[64];

            if (!eh_palavra_conteudo(palavras_guia[i])) {
                continue;
            }
            if (!resolver_semente(ar, palavras_guia[i], resolvida,
                                  sizeof resolvida)) {
                continue;
            }
            if (n_sementes < 128 &&
                !semente_ja_existe(sementes, n_sementes, resolvida)) {
                snprintf(sementes[n_sementes], 64, "%s", resolvida);
                n_sementes++;
            }
        }
    }
    /* Candidatos: uma frase por semente. Vence o candidato mais
     * proximo do guia (mais palavras de conteudo em comum com a
     * melhor lembranca); sem guia, a sobreposicao e 0 para todos.
     * Em empate, a frase valida mais longa; depois, a de maior
     * confianca media. O desempate e estrito (so "melhor que"
     * troca o vencedor), entao a escolha e deterministica. Sem a
     * proximidade do guia, "qual é a capital da frança?" gerava
     * "Capital do brasil é um animal." (6 palavras) em vez de
     * "França é paris." (3 palavras, o guia). */
    for (i = 0; i < n_sementes; i++) {
        char cand[GERACAO_MAX_PALAVRAS][64];
        float conf = 0.0f;
        int sobre = 0;
        int n = 0;
        int j = 0;

        n = gerar_de_semente(ar, sementes[i], cand, &conf);
        if (n == 0) {
            continue;
        }
        for (j = 0; j < n; j++) {
            int k = 0;

            if (!eh_palavra_conteudo(cand[j])) {
                continue;
            }
            for (k = 0; k < n_guia; k++) {
                if (eh_palavra_conteudo(palavras_guia[k]) &&
                    (strcmp(cand[j], palavras_guia[k]) == 0 ||
                     morph_mesmo_radical(cand[j], palavras_guia[k]))) {
                    sobre++;
                    break;
                }
            }
        }
        if (sobre > melhor_sobre ||
            (sobre == melhor_sobre && n > melhor_n) ||
            (sobre == melhor_sobre && n == melhor_n &&
             conf > melhor_conf)) {
            for (j = 0; j < n; j++) {
                /* A palavra cabe em 64 bytes incluindo o NUL. Limita a
                 * leitura a 63 mesmo se o compilador nao inferir esse
                 * limite ao analisar a matriz de candidatas. */
                snprintf(melhor[j], sizeof melhor[j], "%.63s", cand[j]);
            }
            melhor_n = n;
            melhor_sobre = sobre;
            melhor_conf = conf;
        }
    }
    if (melhor_n == 0) {
        out[0] = '\0';
        return 0;
    }
    montar_frase(melhor, melhor_n, out, out_size);
    return 1;
}

int geracao_responder(AutoReg *ar, const char *pergunta,
                      char *out, size_t out_size)
{
    return geracao_responder_guiada(ar, pergunta, NULL, out, out_size);
}
