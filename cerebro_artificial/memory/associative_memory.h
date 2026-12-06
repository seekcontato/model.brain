/* associative_memory.h - Memoria associativa (Etapa 3). Relacoes entre infos. */
#ifndef CEREBRO_ASSOCIATIVE_MEMORY_H
#define CEREBRO_ASSOCIATIVE_MEMORY_H

typedef struct {
    unsigned long a;
    unsigned long b;
    float strength; /* 0.0 a 1.0 */
} Association;

typedef struct {
    Association *items;
    unsigned int count;
    unsigned int capacity;
} AssociativeMemory;

AssociativeMemory *assoc_create(void);
void assoc_destroy(AssociativeMemory *am);
/* Cria ou reforca uma associacao entre dois ids. */
void assoc_add(AssociativeMemory *am, unsigned long a, unsigned long b,
               float strength);
/* Lista os ids associados a id (ate max_out). Devolve a quantidade. */
int assoc_get_related(const AssociativeMemory *am, unsigned long id,
                      unsigned long *out, int max_out);
/* Forca da associacao entre a e b (0.0 se nao existe). */
float assoc_strength(const AssociativeMemory *am, unsigned long a, unsigned long b);
/* Garante que a associacao exista com ao menos min_strength: se nao
 * existe, cria; se existe mais fraca, eleva; nunca enfraquece.
 * Serve para restaurar associacoes salvas (ex.: retomada de treino). */
void assoc_restore(AssociativeMemory *am, unsigned long a, unsigned long b,
                   float min_strength);
unsigned int assoc_count(const AssociativeMemory *am);
#endif
