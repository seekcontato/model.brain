/* input.h - Entrada do usuario (Etapa 10). */
#ifndef CEREBRO_INPUT_H
#define CEREBRO_INPUT_H

#include <stddef.h>

/* Le uma linha do terminal (stdin). Devolve 1 se leu, 0 em EOF/erro. */
int input_read_line(char *buf, size_t size);
#endif
