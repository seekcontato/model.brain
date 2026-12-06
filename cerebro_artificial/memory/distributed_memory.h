/* distributed_memory.h - Memoria distribuida (Etapa 3).
 * Uma lembranca e um padrao distribuido de neuronios e conexoes,
 * nao um registro isolado. */
#ifndef CEREBRO_DISTRIBUTED_MEMORY_H
#define CEREBRO_DISTRIBUTED_MEMORY_H

typedef struct {
    unsigned long id;
    unsigned long *neuron_ids;
    float *weights;
    unsigned int count;
    float importance;      /* 0.0 a 1.0; >= 0.8 e protegido do esquecimento */
    unsigned long uses;
    unsigned long last_used; /* ciclo da ultima ativacao */
    char label[128];
} Pattern;

typedef struct {
    Pattern *patterns;
    unsigned int count;
    unsigned int capacity;
    unsigned long next_id;
} DistributedMemory;

DistributedMemory *distmem_create(void);
void distmem_destroy(DistributedMemory *dm);
/* Armazena um padrao (rotulo + neuronios participantes). Devolve o id. */
unsigned long distmem_store(DistributedMemory *dm, const char *label,
                            const unsigned long *neuron_ids,
                            const float *weights, unsigned int count,
                            float importance);
/* Recupera o padrao mais parecido com os neuronios da pista.
 * Em *score sai a similaridade (0.0 a 1.0). Devolve o id ou 0. */
unsigned long distmem_recall(DistributedMemory *dm,
                             const unsigned long *cue_ids, unsigned int cue_count,
                             float *score);
/* Reforca um padrao (aumenta importancia e usos). */
void distmem_strengthen(DistributedMemory *dm, unsigned long pattern_id,
                        float amount);
/* Busca um padrao pelo id; NULL se nao existir. */
Pattern *distmem_find(DistributedMemory *dm, unsigned long id);
unsigned int distmem_count(const DistributedMemory *dm);
#endif
