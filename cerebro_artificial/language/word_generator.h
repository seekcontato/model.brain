/* word_generator.h - Criacao de palavras novas (Etapa 2/5).
 * Combina silabas aprendidas para propor palavras desconhecidas. */
#ifndef CEREBRO_WORD_GENERATOR_H
#define CEREBRO_WORD_GENERATOR_H

#include "language/lexical_network.h"

typedef struct {
    Lexicon *lex;
    char syllables[512][16];
    unsigned int syllable_count;
} WordGenerator;

WordGenerator *wordgen_create(Lexicon *lex);
void wordgen_destroy(WordGenerator *wg);
/* Coleta silabas das palavras conhecidas no lexico. */
void wordgen_collect(WordGenerator *wg);
/* Gera uma palavra nova (que nao existe no lexico). Devolve 1 se ok. */
int wordgen_generate(WordGenerator *wg, char *out, int out_size);
/* Registra a palavra nova no lexico com o significado proposto. */
unsigned long wordgen_register(WordGenerator *wg, const char *word);
unsigned int wordgen_syllable_count(const WordGenerator *wg);
#endif
