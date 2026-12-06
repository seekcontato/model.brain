/* cognitive_metabolism.h - Metabolismo cognitivo (Etapa 7).
 * Orcamento computacional simulado (nao energia biologica real). */
#ifndef CEREBRO_COGNITIVE_METABOLISM_H
#define CEREBRO_COGNITIVE_METABOLISM_H

#define MET_REST          0
#define MET_PERCEPTION    1
#define MET_CONVERSATION  2
#define MET_THOUGHT       3
#define MET_DEEP_THOUGHT  4
#define MET_LEARNING      5
#define MET_CONSOLIDATION 6
#define MET_RECOVERY      7

typedef struct {
    int state;                 /* MET_* */
    float energy;              /* 0.0 a 1.0 */
    float budget;              /* orcamento por ciclo */
    unsigned int max_cycles;   /* limite contra processamento infinito */
    unsigned int depth;        /* profundidade de raciocinio atual */
    unsigned int cycles_used;
} Metabolism;

Metabolism *metabolism_create(float budget, unsigned int max_cycles);
void metabolism_destroy(Metabolism *m);
/* Muda o estado metabolico. */
void metabolism_set_state(Metabolism *m, int state);
/* Gasta energia; devolve 1 se havia saldo, 0 se estourou o orcamento. */
int metabolism_spend(Metabolism *m, float amount);
/* Recupera energia (repouso/consolidacao). */
void metabolism_recover(Metabolism *m, float amount);
/* Profundidade adaptativa: complexidade 0.0..1.0 -> profundidade 1..8. */
unsigned int metabolism_adaptive_depth(Metabolism *m, float complexity);
/* Nome legivel do estado. */
const char *metabolism_state_name(int state);
#endif
