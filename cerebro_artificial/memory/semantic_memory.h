/* semantic_memory.h - Memoria semantica (Etapa 3). Fatos e conceitos. */
#ifndef CEREBRO_SEMANTIC_MEMORY_H
#define CEREBRO_SEMANTIC_MEMORY_H

typedef struct {
    char subject[64];
    char relation[32];
    char object[64];
    float confidence; /* 0.0 a 1.0 */
} Fact;

typedef struct {
    Fact *facts;
    unsigned int count;
    unsigned int capacity;
} SemanticMemory;

SemanticMemory *semmem_create(void);
void semmem_destroy(SemanticMemory *sm);
/* Adiciona um fato (ou reforca a confianca se ja existe). Devolve 1 se ok. */
int semmem_add_fact(SemanticMemory *sm, const char *subject,
                    const char *relation, const char *object, float confidence);
/* Consulta: o que se sabe sobre subject+relation? Escreve em out.
 * Devolve 1 se encontrou, 0 se nao sabe. */
int semmem_query(const SemanticMemory *sm, const char *subject,
                 const char *relation, char *out, int out_size);
/* Confianca de um fato exato (-1.0 se o fato nao existe). */
float semmem_fact_confidence(const SemanticMemory *sm, const char *subject,
                             const char *relation, const char *object);
/* Reforca um fato existente somando delta a confianca (maximo 1.0).
 * Devolve 1 se o fato existe e foi reforcado, 0 se nao existe. */
int semmem_reinforce_fact(SemanticMemory *sm, const char *subject,
                          const char *relation, const char *object,
                          float delta);
unsigned int semmem_count(const SemanticMemory *sm);
#endif
