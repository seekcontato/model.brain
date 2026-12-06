/* dialogue.h - Dialogo: o ciclo completo de uma conversa (Etapa 10).
 * ENTRADA -> memoria -> pensamento interno -> pensamento verbal ->
 * autocorrecao -> RESPOSTA (com aprendizado em segundo plano). */
#ifndef CEREBRO_DIALOGUE_H
#define CEREBRO_DIALOGUE_H

#include <stddef.h>

typedef struct Brain Brain;

/* Processa uma entrada do usuario e escreve a resposta em out.
 * Devolve 1 se respondeu, 0 se nao soube responder. */
int dialogue_respond(Brain *brain, const char *input, char *out, size_t out_size);
#endif
