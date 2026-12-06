/* self_correction.h - Autocorrecao e monitoramento (Etapa 4).
 * Detecta erros na propria formulacao e corrige antes de responder. */
#ifndef CEREBRO_SELF_CORRECTION_H
#define CEREBRO_SELF_CORRECTION_H

#define ISSUE_NONE            0
#define ISSUE_INCOMPLETE      1
#define ISSUE_CONTRADICTION   2
#define ISSUE_LOW_CONFIDENCE  4
#define ISSUE_NO_EVIDENCE     8
#define ISSUE_EMPTY           16

/* Analisa uma resposta: devolve uma mascara de ISSUE_* (0 = sem problemas). */
int self_correction_check(const char *response, const char *question,
                          float confidence);
/* Corrige a resposta (remove repeticoes obvias, adiciona ressalva quando a
 * confianca e baixa). Escreve em out. Devolve 1 se alterou algo. */
int self_correction_fix(const char *response, float confidence,
                        char *out, int out_size);
#endif
