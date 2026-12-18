/* input.c - Entrada do usuario (Etapa 10).
 * Le a linha completa do terminal, aumentando o buffer conforme preciso.
 * Em pt-BR. */
#include "communication/input.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Descarta o restante da linha atual depois de uma falha de alocacao. */
static void descartar_resto_da_linha(void)
{
    int c = 0;

    while ((c = fgetc(stdin)) != EOF && c != '\n') {
    }
}

/* Le uma linha completa de stdin. O buffer cresce conforme necessario e
 * e reutilizado na proxima chamada. Devolve 1 se leu uma linha (inclusive
 * vazia) ou 0 em EOF/erro; o chamador deve liberar *buf ao terminar. */
int input_read_line(char **buf, size_t *capacity)
{
    size_t length = 0;
    int c = 0;

    if (buf == NULL || capacity == NULL) {
        return 0;
    }
    if (*buf == NULL || *capacity < 2) {
        char *novo = (char *)realloc(*buf, 128);

        if (novo == NULL) {
            descartar_resto_da_linha();
            return 0;
        }
        *buf = novo;
        *capacity = 128;
    }

    while ((c = fgetc(stdin)) != EOF && c != '\n') {
        if (length >= *capacity - 1) {
            size_t nova_capacidade = 0;
            char *novo = NULL;

            if (*capacity > SIZE_MAX / 2) {
                descartar_resto_da_linha();
                (*buf)[0] = '\0';
                return 0;
            }
            nova_capacidade = *capacity * 2;
            novo = (char *)realloc(*buf, nova_capacidade);
            if (novo == NULL) {
                descartar_resto_da_linha();
                (*buf)[0] = '\0';
                return 0;
            }
            *buf = novo;
            *capacity = nova_capacidade;
        }
        (*buf)[length++] = (char)c;
    }
    if (c == EOF && length == 0) {
        (*buf)[0] = '\0';
        return 0;
    }
    while (length > 0 && (*buf)[length - 1] == '\r') {
        length--;
    }
    (*buf)[length] = '\0';
    return 1;
}
