/* forgetting.h - Esquecimento com protecao (Etapa 3).
 * Enfraquece o pouco usado e remove o redundante, mas preserva
 * padroes importantes. */
#ifndef CEREBRO_FORGETTING_H
#define CEREBRO_FORGETTING_H

#include "memory/distributed_memory.h"

#define FORGET_PROTECT_IMPORTANCE 0.8f

/* Aplica o esquecimento: decai importancia de padroes nao usados e remove
 * os que cairem abaixo do limiar (exceto os protegidos).
 * Devolve quantos padroes foram removidos. */
unsigned int forgetting_run(DistributedMemory *dm, unsigned long tick,
                            float threshold);
/* Marca um padrao como protegido (importancia maxima). */
void forgetting_protect(DistributedMemory *dm, unsigned long pattern_id);
#endif
