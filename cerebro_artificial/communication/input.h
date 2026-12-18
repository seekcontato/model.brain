/* input.h - Entrada do usuario (Etapa 10). */
#ifndef CEREBRO_INPUT_H
#define CEREBRO_INPUT_H

#include <stddef.h>

/* Le uma linha completa do terminal (stdin), inclusive acima de 1.023
 * bytes. O buffer cresce e e reutilizado; o chamador deve liberar *buf.
 * Devolve 1 se leu uma linha (inclusive vazia), 0 em EOF/erro. */
int input_read_line(char **buf, size_t *capacity);
#endif
