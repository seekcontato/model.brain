/* association.h - Associacao entre conceitos (Etapa 4).
 * Liga o pensamento interno a memoria associativa e semantica. */
#ifndef CEREBRO_ASSOCIATION_H
#define CEREBRO_ASSOCIATION_H

#include "language/semantic_network.h"
#include "memory/associative_memory.h"

/* Encontra conceitos associados a name (rede semantica + memoria).
 * Devolve a quantidade encontrada (ate max_out). */
int association_find(SemanticNet *sn, AssociativeMemory *am, const char *name,
                     char out[][64], int max_out);
/* Reforca a associacao entre dois conceitos. */
void association_strengthen(SemanticNet *sn, AssociativeMemory *am,
                            const char *a, const char *b, float amount);
#endif
