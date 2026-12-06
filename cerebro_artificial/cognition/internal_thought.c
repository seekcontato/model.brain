/* internal_thought.c - Segundo plano: pensamento interno (Etapa 4).
 * Associacoes, hipoteses e avaliacao que nao precisam ser verbalizadas.
 * Processo computacional, nao afirmacao de consciencia. */
#include "cognition/internal_thought.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Copia src para dst em minusculas (apenas ASCII; bytes acentuados
 * UTF-8 passam intactos, o que mantem a comparacao por bytes valida). */
static void para_minusculas(char *dst, const char *src, size_t dst_size)
{
    size_t i;

    if (dst_size == 0) {
        return;
    }
    for (i = 0; src[i] != '\0' && i + 1 < dst_size; i++) {
        char c = src[i];
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        dst[i] = c;
    }
    dst[i] = '\0';
}

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8, que tem o bit alto ligado). */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Extrai as palavras de texto (minusculas) para palavras[][64].
 * Devolve a quantidade extraida. */
static int extrair_palavras(const char *texto, char palavras[][64],
                            int max_palavras)
{
    int total = 0;
    const char *p = texto;

    if (texto == NULL) {
        return 0;
    }
    while (*p != '\0' && total < max_palavras) {
        char buf[64];
        size_t n = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p) &&
               n + 1 < sizeof buf) {
            char c = *p;
            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            buf[n++] = c;
            p++;
        }
        /* Descarta o resto de uma palavra maior que o buffer. */
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        buf[n] = '\0';
        if (n > 0) {
            snprintf(palavras[total], 64, "%s", buf);
            total++;
        }
    }
    return total;
}

/* Adiciona uma nota ao pensamento interno (sem estourar o limite). */
static void adicionar_nota(InternalThought *it, const char *nota)
{
    if (it->note_count >= 8u) {
        return;
    }
    snprintf(it->notes[it->note_count], sizeof it->notes[it->note_count],
             "%s", nota);
    it->note_count++;
}

InternalThought *internal_create(void)
{
    InternalThought *it = calloc(1, sizeof *it);

    if (it == NULL) {
        return NULL;
    }
    it->note_count = 0;
    it->found_contradiction = 0;
    it->missing_knowledge = 0;
    it->cycles_used = 0;
    return it;
}

void internal_destroy(InternalThought *it)
{
    free(it);
}

/* Processa a entrada internamente: gera notas, detecta contradicao com o
 * contexto conhecido e sinaliza conhecimento ausente. Devolve nº de notas. */
int internal_process(InternalThought *it, const char *input,
                     const char *known_context)
{
    char nota[256];
    char contexto_baixo[1024];
    int contexto_vazio;
    char palavras[32][64];
    int n_palavras;
    int i;
    int nega = 0;

    if (it == NULL) {
        return 0;
    }
    it->note_count = 0;
    it->found_contradiction = 0;
    it->missing_knowledge = 0;
    it->cycles_used++;

    if (input == NULL || input[0] == '\0') {
        adicionar_nota(it, "Entrada vazia: nada para processar internamente.");
        return (int)it->note_count;
    }
    snprintf(nota, sizeof nota, "Entrada analisada: %.200s", input);
    adicionar_nota(it, nota);

    contexto_vazio = (known_context == NULL || known_context[0] == '\0');
    if (contexto_vazio) {
        it->missing_knowledge = 1;
        adicionar_nota(it, "Conhecimento ausente: nenhum contexto conhecido "
                           "para esta entrada.");
        return (int)it->note_count;
    }
    para_minusculas(contexto_baixo, known_context, sizeof contexto_baixo);
    adicionar_nota(it, "Contexto conhecido disponível para associação.");

    n_palavras = extrair_palavras(input, palavras, 32);
    for (i = 0; i < n_palavras; i++) {
        if (strcmp(palavras[i], "não") == 0 ||
            strcmp(palavras[i], "nao") == 0) {
            nega = 1;
        }
    }
    /* Associacao: alguma palavra da entrada aparece no contexto? */
    for (i = 0; i < n_palavras; i++) {
        if (strlen(palavras[i]) < 3) {
            continue;
        }
        if (strstr(contexto_baixo, palavras[i]) != NULL) {
            snprintf(nota, sizeof nota,
                     "Associação encontrada: \"%.100s\" aparece no contexto "
                     "conhecido.", palavras[i]);
            adicionar_nota(it, nota);
            break;
        }
    }
    /* Contradicao: a entrada nega ("não") algo afirmado no contexto. */
    if (nega) {
        for (i = 0; i < n_palavras; i++) {
            if (strcmp(palavras[i], "não") == 0 ||
                strcmp(palavras[i], "nao") == 0) {
                continue;
            }
            if (strlen(palavras[i]) < 3) {
                continue;
            }
            if (strstr(contexto_baixo, palavras[i]) != NULL) {
                it->found_contradiction = 1;
                adicionar_nota(it, "Contradição detectada: a entrada nega "
                                   "algo presente no contexto conhecido.");
                break;
            }
        }
    }
    return (int)it->note_count;
}

/* Devolve a nota i (NULL se fora do alcance). */
const char *internal_note(const InternalThought *it, unsigned int i)
{
    if (it == NULL || i >= it->note_count) {
        return NULL;
    }
    return it->notes[i];
}
