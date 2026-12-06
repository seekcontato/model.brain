/* limits.h - Limites de seguranca e estabilidade (Etapa 10/19 do plano). */
#ifndef CEREBRO_LIMITS_H
#define CEREBRO_LIMITS_H

typedef struct {
    unsigned int max_neurons;
    unsigned int max_synapses;
    unsigned int max_ram_mb;
    unsigned int max_thought_cycles;
    unsigned int max_intentions;
} Limits;

/* Limites padrao para a primeira versao (pequena e segura). */
Limits limits_default(void);
/* 1 se a contagem de neuronios esta dentro do limite. */
int limits_check_neurons(const Limits *l, unsigned int count);
/* 1 se a contagem de sinapses esta dentro do limite. */
int limits_check_synapses(const Limits *l, unsigned int count);
/* 1 se os ciclos de pensamento estao dentro do limite. */
int limits_check_cycles(const Limits *l, unsigned int cycles);
#endif
