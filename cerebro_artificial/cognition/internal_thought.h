/* internal_thought.h - Segundo plano: pensamento interno (Etapa 4).
 * Associacoes, hipoteses e avaliacao que nao precisam ser verbalizadas.
 * Processo computacional, nao afirmacao de consciencia. */
#ifndef CEREBRO_INTERNAL_THOUGHT_H
#define CEREBRO_INTERNAL_THOUGHT_H

typedef struct {
    char notes[8][256];
    unsigned int note_count;
    int found_contradiction;
    int missing_knowledge;
    unsigned int cycles_used;
} InternalThought;

InternalThought *internal_create(void);
void internal_destroy(InternalThought *it);
/* Processa a entrada internamente: gera notas, detecta contradicao com o
 * contexto conhecido e sinaliza conhecimento ausente. Devolve nº de notas. */
int internal_process(InternalThought *it, const char *input,
                     const char *known_context);
/* Devolve a nota i (NULL se fora do alcance). */
const char *internal_note(const InternalThought *it, unsigned int i);
#endif
