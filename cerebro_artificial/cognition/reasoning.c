/* reasoning.c - Sistema de raciocinio (Etapa 5).
 * Identifica o problema, cria hipoteses, avalia evidencias e conclui.
 * Com mecanismo de incerteza: se nao sabe, diz que nao sabe. */
#include "cognition/reasoning.h"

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

/* Palavras comuns demais para servirem de evidencia sozinhas. */
static int eh_palavra_vazia(const char *palavra)
{
    static const char *vazias[] = {
        "o", "a", "os", "as", "um", "uma", "uns", "umas",
        "de", "do", "da", "dos", "das", "em", "no", "na", "nos", "nas",
        "que", "para", "com", "por", "se", "e", "ou", "como", "mais",
        "mas", "seu", "sua", "seus", "suas", "isso", "esta", "este",
        "isto", "qual", "quais", "quando", "onde", "ser", "sao",
        "foi", "foram", "era", "eram", "sobre", "entre", "ate",
        NULL
    };
    int i;

    for (i = 0; vazias[i] != NULL; i++) {
        if (strcmp(palavra, vazias[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Remove espacos das pontas de uma parte e copia para destino. */
static void copiar_aparada(char *destino, size_t destino_tamanho,
                           const char *inicio, size_t tamanho)
{
    size_t comeco = 0;
    size_t fim = tamanho;

    while (comeco < tamanho &&
           (inicio[comeco] == ' ' || inicio[comeco] == '\t')) {
        comeco++;
    }
    while (fim > comeco &&
           (inicio[fim - 1] == ' ' || inicio[fim - 1] == '\t')) {
        fim--;
    }
    if (fim - comeco >= destino_tamanho) {
        fim = comeco + destino_tamanho - 1;
    }
    memcpy(destino, inicio + comeco, fim - comeco);
    destino[fim - comeco] = '\0';
}

/* Divide um problema em partes (separa por " e " / virgulas).
 * Devolve a quantidade de partes (ate max_parts). */
int reasoning_split_problem(const char *problem, char parts[][128],
                            int max_parts)
{
    int total = 0;
    const char *p;
    const char *inicio_parte;

    if (problem == NULL || parts == NULL || max_parts <= 0) {
        return 0;
    }
    p = problem;
    inicio_parte = problem;
    while (*p != '\0') {
        int fim_aqui = 0;

        if (*p == ',') {
            fim_aqui = 1;
        } else if (*p == ' ' && p[1] == 'e' && p[2] == ' ') {
            /* Separador " e " (com espacos). */
            fim_aqui = 1;
        }
        if (fim_aqui) {
            size_t tamanho = (size_t)(p - inicio_parte);
            char aparada[128];

            copiar_aparada(aparada, sizeof aparada, inicio_parte, tamanho);
            if (aparada[0] != '\0' && total < max_parts) {
                snprintf(parts[total], 128, "%s", aparada);
                total++;
            }
            if (*p == ',') {
                p++;
            } else {
                p += 3; /* pula " e " */
            }
            inicio_parte = p;
            continue;
        }
        p++;
    }
    if (inicio_parte[0] != '\0' && total < max_parts) {
        char aparada[128];

        copiar_aparada(aparada, sizeof aparada, inicio_parte,
                       strlen(inicio_parte));
        if (aparada[0] != '\0') {
            snprintf(parts[total], 128, "%s", aparada);
            total++;
        }
    }
    return total;
}

/* Avalia hipoteses contra as evidencias: escolhe a melhor.
 * Em *confidence sai a confianca (0.0 a 1.0). Devolve o indice escolhido. */
int reasoning_evaluate_hypotheses(const char *hypotheses[], int n_hypotheses,
                                  const char *evidence, float *confidence)
{
    char evidencia_baixa[2048];
    int melhor_indice = -1;
    int melhor_sobreposicao = -1;
    float melhor_confianca = 0.0f;
    int i;

    if (confidence != NULL) {
        *confidence = 0.0f;
    }
    if (hypotheses == NULL || n_hypotheses <= 0) {
        return -1;
    }
    if (evidence == NULL) {
        evidence = "";
    }
    para_minusculas(evidencia_baixa, evidence, sizeof evidencia_baixa);

    for (i = 0; i < n_hypotheses; i++) {
        char palavras[32][64];
        int n_palavras;
        int sobreposicao = 0;
        int j;
        float confianca;

        if (hypotheses[i] == NULL) {
            continue;
        }
        n_palavras = extrair_palavras(hypotheses[i], palavras, 32);
        for (j = 0; j < n_palavras; j++) {
            if (strlen(palavras[j]) < 3) {
                continue;
            }
            if (strstr(evidencia_baixa, palavras[j]) != NULL) {
                sobreposicao++;
            }
        }
        if (n_palavras > 0) {
            confianca = (float)sobreposicao / (float)n_palavras;
        } else {
            confianca = 0.0f;
        }
        if (sobreposicao > melhor_sobreposicao) {
            melhor_sobreposicao = sobreposicao;
            melhor_indice = i;
            melhor_confianca = confianca;
        }
    }
    if (confidence != NULL) {
        *confidence = melhor_confianca;
    }
    return melhor_indice;
}

/* Resolve um problema usando os fatos conhecidos.
 * Se os fatos nao bastam, *knows = 0 e conclusion fica vazia (nao inventa).
 * Devolve 1 se concluiu, 0 se nao sabe. */
int reasoning_solve(const char *problem, const char *facts,
                    char *conclusion, int conclusion_size,
                    float *confidence, int *knows)
{
    char fatos_baixos[2048];
    char palavras[32][64];
    int n_palavras;
    int i;
    int encontros = 0;

    if (confidence != NULL) {
        *confidence = 0.0f;
    }
    if (knows != NULL) {
        *knows = 0;
    }
    if (conclusion != NULL && conclusion_size > 0) {
        conclusion[0] = '\0';
    }
    if (problem == NULL || facts == NULL || facts[0] == '\0') {
        return 0;
    }
    para_minusculas(fatos_baixos, facts, sizeof fatos_baixos);
    n_palavras = extrair_palavras(problem, palavras, 32);
    for (i = 0; i < n_palavras; i++) {
        if (strlen(palavras[i]) < 3) {
            continue;
        }
        if (eh_palavra_vazia(palavras[i])) {
            continue;
        }
        if (strstr(fatos_baixos, palavras[i]) != NULL) {
            encontros++;
        }
    }
    if (encontros == 0) {
        return 0;
    }
    if (knows != NULL) {
        *knows = 1;
    }
    if (confidence != NULL) {
        /* 1 encontro -> 0.7; 2 -> 0.8; 3 ou mais -> 0.9. */
        float conf = 0.6f + 0.1f * (float)(encontros < 3 ? encontros : 3);
        if (conf > 0.9f) {
            conf = 0.9f;
        }
        *confidence = conf;
    }
    if (conclusion != NULL && conclusion_size > 0) {
        snprintf(conclusion, (size_t)conclusion_size,
                 "Com base nos fatos: %s", facts);
    }
    return 1;
}
