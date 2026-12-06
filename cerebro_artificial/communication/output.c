/* output.c - Saida para o usuario (Etapa 10).
 * Imprime as respostas do cerebro com o prefixo "Cérebro: ".
 * Em pt-BR. */
#include "communication/output.h"

#include <stdio.h>

/* Imprime uma linha de resposta do cerebro. */
void output_print(const char *text)
{
    if (text == NULL) {
        text = "";
    }
    printf("Cérebro: %s\n", text);
    fflush(stdout);
}

/* Imprime uma linha de status do sistema. */
void output_print_status(const char *text)
{
    if (text == NULL) {
        text = "";
    }
    printf("[sistema] %s\n", text);
    fflush(stdout);
}
