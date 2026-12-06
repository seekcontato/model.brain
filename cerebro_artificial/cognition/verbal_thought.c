/* verbal_thought.c - Primeiro plano: pensamento verbal (Etapa 4).
 * Formula o que sera comunicado, usando o contexto recuperado da
 * memoria quando houver; sem contexto suficiente, admite que nao sabe. */
#include "cognition/verbal_thought.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

VerbalThought *verbal_create(void)
{
    VerbalThought *vt = calloc(1, sizeof *vt);

    if (vt == NULL) {
        return NULL;
    }
    vt->draft[0] = '\0';
    vt->has_draft = 0;
    return vt;
}

void verbal_destroy(VerbalThought *vt)
{
    free(vt);
}

/* Formula uma resposta a partir da entrada e do contexto recuperado
 * da memoria. Escreve em out. Devolve 1 se formulou, 0 se nao conseguiu. */
int verbal_formulate(VerbalThought *vt, const char *input,
                     const char *memory_context, char *out, size_t out_size)
{
    if (vt == NULL || input == NULL || input[0] == '\0' ||
        out == NULL || out_size == 0) {
        return 0;
    }
    if (memory_context != NULL && memory_context[0] != '\0') {
        snprintf(out, out_size, "Sobre \"%s\": %s", input, memory_context);
    } else {
        snprintf(out, out_size,
                 "Não sei o suficiente sobre \"%s\" para responder.",
                 input);
    }
    snprintf(vt->draft, sizeof vt->draft, "%s", out);
    vt->has_draft = 1;
    return 1;
}
