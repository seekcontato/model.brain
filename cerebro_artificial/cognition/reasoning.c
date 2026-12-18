/* reasoning.c - Sistema de raciocinio (Etapa 5).
 * Identifica o problema, cria hipoteses, avalia evidencias e conclui.
 * Com mecanismo de incerteza: se nao sabe, diz que nao sabe. */
#include "cognition/reasoning.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

#define REASONING_MAX_EVIDENCE_WORDS 512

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

    if (texto == NULL || palavras == NULL || max_palavras <= 0) {
        return 0;
    }
    while (*p != '\0' && total < max_palavras) {
        char buf[64];
        size_t n = 0;
        int longa_demais = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            char c = *p;
            if (n + 1 < sizeof buf) {
                if (c >= 'A' && c <= 'Z') {
                    c = (char)(c - 'A' + 'a');
                }
                buf[n++] = c;
            } else {
                longa_demais = 1;
            }
            p++;
        }
        if (!longa_demais && n > 0) {
            buf[n] = '\0';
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

/* Conta palavras relevantes distintas; correspondencia exige token inteiro. */
static int contar_sobreposicao(char consulta[][64], int n_consulta,
                               char evidencia[][64], int n_evidencia,
                               int *total_relevante)
{
    int total = 0;
    int encontro = 0;
    int i;

    for (i = 0; i < n_consulta; i++) {
        int j;
        int repetida = 0;

        if (strlen(consulta[i]) < 3 || eh_palavra_vazia(consulta[i])) {
            continue;
        }
        for (j = 0; j < i; j++) {
            if (strcmp(consulta[i], consulta[j]) == 0) {
                repetida = 1;
                break;
            }
        }
        if (repetida) {
            continue;
        }
        total++;
        for (j = 0; j < n_evidencia; j++) {
            if (strcmp(consulta[i], evidencia[j]) == 0) {
                encontro++;
                break;
            }
        }
    }
    if (total_relevante != NULL) {
        *total_relevante = total;
    }
    return encontro;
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
    char evidencia_palavras[REASONING_MAX_EVIDENCE_WORDS][64];
    int n_evidencia = 0;
    int melhor_indice = -1;
    int melhor_sobreposicao = 0;
    int melhor_total = 1;
    float melhor_confianca = 0.0f;
    int i;

    if (confidence != NULL) {
        *confidence = 0.0f;
    }
    if (hypotheses == NULL || n_hypotheses <= 0) {
        return -1;
    }
    n_evidencia = extrair_palavras(evidence, evidencia_palavras,
                                   REASONING_MAX_EVIDENCE_WORDS);

    for (i = 0; i < n_hypotheses; i++) {
        char palavras[32][64];
        int n_palavras;
        int total_relevante = 0;
        int sobreposicao;
        float confianca;

        if (hypotheses[i] == NULL) {
            continue;
        }
        n_palavras = extrair_palavras(hypotheses[i], palavras, 32);
        sobreposicao = contar_sobreposicao(palavras, n_palavras,
                                           evidencia_palavras, n_evidencia,
                                           &total_relevante);
        /* Uma palavra isolada pode ser coincidencia; exige dois termos
         * relevantes e ao menos metade dos termos da hipotese. */
        if (sobreposicao < 2 || total_relevante == 0 ||
            sobreposicao * 2 < total_relevante) {
            continue;
        }
        confianca = (float)sobreposicao / (float)total_relevante;
        if (melhor_indice < 0 ||
            sobreposicao * melhor_total > melhor_sobreposicao * total_relevante ||
            (sobreposicao * melhor_total == melhor_sobreposicao * total_relevante &&
             sobreposicao > melhor_sobreposicao)) {
            melhor_indice = i;
            melhor_sobreposicao = sobreposicao;
            melhor_total = total_relevante;
            melhor_confianca = confianca;
        }
    }
    if (confidence != NULL && melhor_indice >= 0) {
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
    char palavras[32][64];
    char fatos_palavras[REASONING_MAX_EVIDENCE_WORDS][64];
    int n_palavras;
    int n_fatos;
    int relevantes = 0;
    int encontros;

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
    n_palavras = extrair_palavras(problem, palavras, 32);
    n_fatos = extrair_palavras(facts, fatos_palavras,
                               REASONING_MAX_EVIDENCE_WORDS);
    encontros = contar_sobreposicao(palavras, n_palavras, fatos_palavras,
                                    n_fatos, &relevantes);
    if (encontros < 2 || relevantes == 0 || encontros * 2 < relevantes) {
        return 0;
    }
    if (knows != NULL) {
        *knows = 1;
    }
    if (confidence != NULL) {
        /* Heuristica textual: 50% de cobertura -> 0.75; total -> 0.9. */
        *confidence = 0.6f + 0.3f *
                      ((float)encontros / (float)relevantes);
        if (*confidence > 0.9f) {
            *confidence = 0.9f;
        }
    }
    if (conclusion != NULL && conclusion_size > 0) {
        snprintf(conclusion, (size_t)conclusion_size,
                 "Com base nos fatos: %s", facts);
    }
    return 1;
}
