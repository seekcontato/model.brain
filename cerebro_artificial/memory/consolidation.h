/* consolidation.h - Consolidacao da memoria (Etapa 3).
 * Organiza a memoria: reforca o importante e transfere episodios
 * para a memoria semantica. */
#ifndef CEREBRO_CONSOLIDATION_H
#define CEREBRO_CONSOLIDATION_H

#include "memory/distributed_memory.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"

/* Consolida: reforca padroes importantes, transfere episodios importantes
 * para fatos semanticos. Devolve quantos itens foram consolidados. */
unsigned int consolidation_run(DistributedMemory *dm, EpisodicMemory *em,
                               SemanticMemory *sm, unsigned long tick);
#endif
