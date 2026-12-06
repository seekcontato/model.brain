/* input.c - Entrada do usuario (Etapa 10).
 * Le linhas do terminal com fgets e remove a quebra de linha.
 * Em pt-BR. */
#include "communication/input.h"

#include <stdio.h>
#include <string.h>

/* Le uma linha do terminal (stdin). Devolve 1 se leu, 0 em EOF/erro. */
int input_read_line(char *buf, size_t size)
{
    size_t n;

    if (buf == NULL || size == 0) {
        return 0;
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0; /* EOF (Ctrl+D) ou erro */
    }
    n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
        buf[n - 1] = '\0';
        n--;
    }
    return 1;
}
