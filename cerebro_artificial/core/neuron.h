/* neuron.h - Neuronio individual do cerebro artificial (Etapa 1).
 * Cada neuronio tem identidade propria, estado, potencial, energia
 * (orcamento metabolico simulado), importancia, idade, regiao,
 * especializacao e plasticidade. Em pt-BR. */
#ifndef CEREBRO_NEURON_H
#define CEREBRO_NEURON_H

/* Especializacoes possiveis de um neuronio. */
#define SPEC_GERAL       0
#define SPEC_CARACTERE   1
#define SPEC_LEXICAL     2
#define SPEC_SEMANTICO   3
#define SPEC_MEMORIA     4
#define SPEC_RACIOCINIO  5
#define SPEC_MOTOR       6

typedef struct {
    unsigned long id;
    float activation;    /* atividade atual: 0.0 a 1.0 */
    float potential;     /* estado de ativacao acumulado */
    float energy;        /* orcamento metabolico simulado: 0.0 a 1.0 */
    float importance;    /* relevancia para a rede: 0.0 a 1.0 */
    unsigned int age;    /* tempo desde a criacao, em ciclos */
    unsigned int region_id;
    int alive;           /* 1 = vivo, 0 = morto/podado */
    float plasticity;    /* capacidade de adaptacao: 0.0 a 1.0 */
    int specialization;  /* um dos SPEC_* */
} Neuron;

/* Cria um neuronio novo com valores iniciais saudaveis. */
Neuron neuron_create(unsigned long id, unsigned int region_id);
/* Recebe um sinal (soma ao potencial). Nao faz nada se morto. */
void neuron_receive(Neuron *n, float signal);
/* Integra o potencial em ativacao (tanh) e gasta um pouco de energia. */
void neuron_integrate(Neuron *n);
/* True (1) se a ativacao passou do limiar de disparo. */
int neuron_fired(const Neuron *n);
/* Envelhece um ciclo; devolve 1 se o neuronio continua vivo. */
int neuron_age_tick(Neuron *n);
/* Muda a especializacao (respeitando a plasticidade: so muda se
 * plasticity >= 0.3). Devolve 1 se mudou, 0 caso contrario. */
int neuron_change_specialization(Neuron *n, int new_spec);
/* Repoe energia (descanso/consolidacao). */
void neuron_rest(Neuron *n, float amount);

#endif
