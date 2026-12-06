/* verbal_thought.h - Primeiro plano: pensamento verbal (Etapa 4).
 * Formula o que sera comunicado. */
#ifndef CEREBRO_VERBAL_THOUGHT_H
#define CEREBRO_VERBAL_THOUGHT_H

#include <stddef.h>

typedef struct {
    char draft[512];
    int has_draft;
} VerbalThought;

VerbalThought *verbal_create(void);
void verbal_destroy(VerbalThought *vt);
/* Formula uma resposta a partir da entrada e do contexto recuperado
 * da memoria. Escreve em out. Devolve 1 se formulou, 0 se nao conseguiu. */
int verbal_formulate(VerbalThought *vt, const char *input,
                     const char *memory_context, char *out, size_t out_size);
#endif
