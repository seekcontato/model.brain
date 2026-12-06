/* self_correction.c - Autocorrecao e monitoramento (Etapa 4).
 * Detecta erros na propria formulacao e corrige antes de responder. */
#include "cognition/self_correction.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

/* Copia src para dst em minusculas (apenas ASCII; bytes acentuados
 * UTF-8 passam intactos, o que mantem a comparacao por bytes valida). */
static void para_minusculas(char *dst, const char *src, size_t dst_size)
{
    size_t i;

    if (dst_size == 0) {
        return;
    }
    for (i = 0; src[i] != '\0' && i + 1 < dst_size; i++) {
        char c = src[i];
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        dst[i] = c;
    }
    dst[i] = '\0';
}

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8, que tem o bit alto ligado). */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Extrai as palavras de texto (minusculas) para palavras[][64].
 * Devolve a quantidade extraida. */
static int extrair_palavras(const char *texto, char palavras[][64],
                            int max_palavras)
{
    int total = 0;
    const char *p = texto;

    if (texto == NULL) {
        return 0;
    }
    while (*p != '\0' && total < max_palavras) {
        char buf[64];
        size_t n = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p) &&
               n + 1 < sizeof buf) {
            char c = *p;
            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            buf[n++] = c;
            p++;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        buf[n] = '\0';
        if (n > 0) {
            snprintf(palavras[total], 64, "%s", buf);
            total++;
        }
    }
    return total;
}

/* 1 se a palavra parece um verbo: esta na lista de formas comuns ou
 * termina com um sufixo verbal tipico. */
static int parece_verbo(const char *palavra)
{
    static const char *verbos[] = {
        "é", "são", "foi", "foram", "ser", "está", "estão", "estava",
        "tem", "têm", "tinha", "vai", "vão", "vou", "fazer", "fez",
        "dizer", "disse", "saber", "sei", "poder", "pode", "querer",
        "quer", "ver", "viu", "dar", "deu", "ficar", "fica", "ficou",
        "haver", "há", "corre", "correu", "anda", "andou", "fala",
        "falou", "gosta", "gostam", "vive", "mora", "come", "comeu",
        "dorme", "dormiu", "pensa", "pensou", "aprende", "aprendeu",
        "ensina", "trabalha", "estuda", "estudou", "joga", "jogou",
        "lê", "leu", "escreve", "escreveu", "chega", "chegou", "sai",
        "saiu", "entra", "entrou", "passa", "passou", "ajuda", "ajudou",
        "precisa", "precisam", "deve", "devem", "consegue", "usa",
        "usou", "cria", "criou", "existe", "existem", "acontece",
        "aconteceu", "parece", "somos", "estamos", "eram", "será",
        "serão", "corre", "corre", "voa", "voou", "nada", "nadou",
        NULL
    };
    static const char *sufixos[] = {
        "ando", "endo", "indo", "aram", "eram", "iram",
        "ado", "ido", "ada", "ida", "aria", "eria", "ira",
        NULL
    };
    int i;
    size_t tamanho = strlen(palavra);

    for (i = 0; verbos[i] != NULL; i++) {
        if (strcmp(palavra, verbos[i]) == 0) {
            return 1;
        }
    }
    for (i = 0; sufixos[i] != NULL; i++) {
        size_t tamanho_sufixo = strlen(sufixos[i]);
        if (tamanho > tamanho_sufixo &&
            strcmp(palavra + tamanho - tamanho_sufixo, sufixos[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* 1 se a resposta admite que nao sabe (sem evidencia para oferecer). */
static int admite_sem_evidencia(const char *resposta_baixa)
{
    static const char *frases[] = {
        "não sei", "nao sei", "não tenho", "nao tenho",
        "sem evidência", "sem evidencia", "não há evidência",
        "nao ha evidencia", "não conheço", "nao conheço",
        "não sei responder", "nao sei responder",
        NULL
    };
    int i;

    for (i = 0; frases[i] != NULL; i++) {
        if (strstr(resposta_baixa, frases[i]) != NULL) {
            return 1;
        }
    }
    return 0;
}

/* Analisa uma resposta: devolve uma mascara de ISSUE_* (0 = sem problemas). */
int self_correction_check(const char *response, const char *question,
                          float confidence)
{
    int problemas = ISSUE_NONE;
    char resposta_baixa[1024];
    char palavras[64][64];
    int n_palavras = 0;
    int tem_verbo = 0;
    int tem_sim = 0;
    int tem_nao = 0;
    int i;

    if (response == NULL || response[0] == '\0') {
        return ISSUE_EMPTY |
               (confidence < 0.4f ? ISSUE_LOW_CONFIDENCE : 0);
    }
    para_minusculas(resposta_baixa, response, sizeof resposta_baixa);
    n_palavras = extrair_palavras(response, palavras, 64);
    if (n_palavras == 0) {
        return ISSUE_EMPTY |
               (confidence < 0.4f ? ISSUE_LOW_CONFIDENCE : 0);
    }
    for (i = 0; i < n_palavras; i++) {
        if (parece_verbo(palavras[i])) {
            tem_verbo = 1;
        }
        if (strcmp(palavras[i], "sim") == 0) {
            tem_sim = 1;
        }
        if (strcmp(palavras[i], "não") == 0 ||
            strcmp(palavras[i], "nao") == 0) {
            tem_nao = 1;
        }
    }
    /* Incompleta: poucas palavras demais ou nenhuma forma verbal. */
    if (n_palavras < 3 || !tem_verbo) {
        problemas |= ISSUE_INCOMPLETE;
    }
    /* Contradicao obvia: afirma e nega ao mesmo tempo. */
    if (tem_sim && tem_nao) {
        problemas |= ISSUE_CONTRADICTION;
    }
    if (confidence < 0.4f) {
        problemas |= ISSUE_LOW_CONFIDENCE;
    }
    /* Sem evidencia: a pergunta pede algo, mas a resposta admite
     * que nao sabe (nao oferece nenhuma evidencia). */
    if (question != NULL && strchr(question, '?') != NULL &&
        admite_sem_evidencia(resposta_baixa)) {
        problemas |= ISSUE_NO_EVIDENCE;
    }
    return problemas;
}

/* Corrige a resposta (remove repeticoes obvias, adiciona ressalva quando a
 * confianca e baixa). Escreve em out. Devolve 1 se alterou algo. */
int self_correction_fix(const char *response, float confidence,
                        char *out, int out_size)
{
    char limpa[1024];
    size_t usado = 0;
    char palavra_anterior[64];
    int alterou = 0;
    const char *p = response;

    if (out == NULL || out_size <= 0) {
        return 0;
    }
    out[0] = '\0';
    if (response == NULL || response[0] == '\0') {
        return 0;
    }
    palavra_anterior[0] = '\0';
    /* Percorre o texto preservando caixa e pontuacao; descarta apenas
     * palavras repetidas em sequencia ("o o gato gato" -> "o gato"). */
    while (*p != '\0') {
        /* Separadores (espacos, pontuacao): guarda em espera ate saber
         * se a proxima palavra sera mantida. */
        const char *inicio_sep = p;
        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            /* Separadores finais (pontuacao): preserva se houve texto. */
            size_t tamanho_sep = (size_t)(p - inicio_sep);
            if (usado > 0 && tamanho_sep > 0 &&
                usado + tamanho_sep < sizeof limpa) {
                memcpy(limpa + usado, inicio_sep, tamanho_sep);
                usado += tamanho_sep;
                limpa[usado] = '\0';
            }
            break;
        }
        {
            const char *inicio_palavra = p;
            char palavra_baixa[64];
            size_t n = 0;
            size_t tamanho_sep = (size_t)(p - inicio_sep);

            while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
                if (n + 1 < sizeof palavra_baixa) {
                    char c = *p;
                    if (c >= 'A' && c <= 'Z') {
                        c = (char)(c - 'A' + 'a');
                    }
                    palavra_baixa[n++] = c;
                }
                p++;
            }
            palavra_baixa[n] = '\0';
            if (palavra_anterior[0] != '\0' &&
                strcmp(palavra_baixa, palavra_anterior) == 0) {
                /* Repeticao: descarta a palavra e os separadores
                 * que a antecediam. */
                alterou = 1;
                continue;
            }
            /* Mantem: copia os separadores pendentes e a palavra. */
            if (usado > 0 && tamanho_sep > 0 &&
                usado + tamanho_sep < sizeof limpa) {
                memcpy(limpa + usado, inicio_sep, tamanho_sep);
                usado += tamanho_sep;
                limpa[usado] = '\0';
            }
            {
                size_t tamanho_palavra = (size_t)(p - inicio_palavra);
                if (usado + tamanho_palavra < sizeof limpa) {
                    memcpy(limpa + usado, inicio_palavra, tamanho_palavra);
                    usado += tamanho_palavra;
                    limpa[usado] = '\0';
                }
            }
            snprintf(palavra_anterior, sizeof palavra_anterior, "%s",
                     palavra_baixa);
        }
    }
    /* Ressalva de incerteza quando a confianca e baixa. */
    if (confidence < 0.4f) {
        const char *ressalva = " (Não tenho certeza sobre esta resposta.)";
        if (usado + strlen(ressalva) < sizeof limpa) {
            memcpy(limpa + usado, ressalva, strlen(ressalva));
            usado += strlen(ressalva);
            limpa[usado] = '\0';
        }
        alterou = 1;
    }
    snprintf(out, (size_t)out_size, "%s", limpa);
    return alterou;
}
