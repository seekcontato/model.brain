#define _POSIX_C_SOURCE 200809L
/* test_input.c - Testes de leitura completa da entrada do terminal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "communication/input.h"

static unsigned int testes_passaram = 0;
static unsigned int testes_total = 0;

#define TESTE(cond) do { \
    testes_total++; \
    if (cond) { \
        testes_passaram++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); \
    } \
} while (0)

int main(void)
{
    const size_t texto_longo_tamanho = 4096;
    FILE *entrada = NULL;
    char *texto_longo = NULL;
    char *linha = NULL;
    size_t capacidade = 0;
    int stdin_original = -1;
    int resultado = 1;

    entrada = tmpfile();
    texto_longo = (char *)malloc(texto_longo_tamanho + 1);
    if (entrada == NULL || texto_longo == NULL) {
        fprintf(stderr, "Não foi possível preparar o teste de entrada.\n");
        resultado = 1;
        goto fim;
    }
    memset(texto_longo, 'x', texto_longo_tamanho);
    texto_longo[texto_longo_tamanho] = '\0';
    if (fwrite(texto_longo, 1, texto_longo_tamanho, entrada) !=
            texto_longo_tamanho ||
        fputs("\nsegunda linha\nlinha final sem quebra", entrada) == EOF ||
        fflush(entrada) != 0 || fseek(entrada, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Não foi possível preparar os dados do teste.\n");
        resultado = 1;
        goto fim;
    }

    stdin_original = dup(STDIN_FILENO);
    if (stdin_original < 0 || dup2(fileno(entrada), STDIN_FILENO) < 0) {
        fprintf(stderr, "Não foi possível redirecionar stdin para o teste.\n");
        resultado = 1;
        goto fim;
    }
    clearerr(stdin);

    TESTE(input_read_line(&linha, &capacidade) == 1);
    TESTE(linha != NULL && strlen(linha) == texto_longo_tamanho);
    TESTE(linha != NULL && memcmp(linha, texto_longo,
                                  texto_longo_tamanho) == 0);
    TESTE(capacidade > texto_longo_tamanho);
    TESTE(input_read_line(&linha, &capacidade) == 1);
    TESTE(strcmp(linha, "segunda linha") == 0);
    TESTE(input_read_line(&linha, &capacidade) == 1);
    TESTE(strcmp(linha, "linha final sem quebra") == 0);
    TESTE(input_read_line(&linha, &capacidade) == 0);

    if (dup2(stdin_original, STDIN_FILENO) < 0) {
        fprintf(stderr, "Não foi possível restaurar stdin após o teste.\n");
        resultado = 1;
        goto fim;
    }
    close(stdin_original);
    stdin_original = -1;
    clearerr(stdin);

    printf("entrada: %u passaram, %u falharam\n", testes_passaram,
           testes_total - testes_passaram);
    resultado = testes_passaram == testes_total ? 0 : 1;

fim:
    if (stdin_original >= 0) {
        (void)dup2(stdin_original, STDIN_FILENO);
        close(stdin_original);
        clearerr(stdin);
    }
    free(linha);
    free(texto_longo);
    if (entrada != NULL) {
        fclose(entrada);
    }
    return resultado;
}
