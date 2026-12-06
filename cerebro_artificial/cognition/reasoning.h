/* reasoning.h - Sistema de raciocinio (Etapa 5).
 * Identifica o problema, cria hipoteses, avalia evidencias e conclui.
 * Com mecanismo de incerteza: se nao sabe, diz que nao sabe. */
#ifndef CEREBRO_REASONING_H
#define CEREBRO_REASONING_H

#include "core/neuron.h"

typedef struct {
    float complexity;     /* 0.0 a 1.0 */
    float uncertainty;    /* 0.0 a 1.0 */
    unsigned int reasoning_depth;
    int internal_thought_active;
    int verbal_thought_active;
} CognitiveState;

/* Divide um problema em partes (separa por " e " / virgulas).
 * Devolve a quantidade de partes (ate max_parts). */
int reasoning_split_problem(const char *problem, char parts[][128], int max_parts);
/* Avalia hipoteses contra as evidencias: escolhe a melhor.
 * Em *confidence sai a confianca (0.0 a 1.0). Devolve o indice escolhido. */
int reasoning_evaluate_hypotheses(const char *hypotheses[], int n_hypotheses,
                                  const char *evidence, float *confidence);
/* Resolve um problema usando os fatos conhecidos.
 * Se os fatos nao bastam, *knows = 0 e conclusion fica vazia (nao inventa).
 * Devolve 1 se concluiu, 0 se nao sabe. */
int reasoning_solve(const char *problem, const char *facts,
                    char *conclusion, int conclusion_size,
                    float *confidence, int *knows);
#endif
