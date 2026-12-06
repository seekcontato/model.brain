/* autoregressive.h - Sistema autorregressivo (Etapa 5).
 * Preve o proximo elemento (palavra) a partir dos anteriores.
 * Prever nao e raciocinar: este modulo so gera sequencias. */
#ifndef CEREBRO_AUTOREGRESSIVE_H
#define CEREBRO_AUTOREGRESSIVE_H

#include "language/lexical_network.h"

typedef struct {
    unsigned long prev_id;
    unsigned long next_id;
    unsigned long count;
} WordBigram;

typedef struct {
    WordBigram *pairs;
    unsigned int count;
    unsigned int capacity;
    Lexicon *lex;
} AutoReg;

AutoReg *autoreg_create(Lexicon *lex);
void autoreg_destroy(AutoReg *ar);
/* Treina com um texto: aprende os bigramas de palavras. */
void autoreg_train_text(AutoReg *ar, const char *text);
/* Preve as proximas palavras mais provaveis apos prev_word.
 * Preenche out_words com ate top_n. Devolve quantos preencheu. */
int autoreg_predict_next(AutoReg *ar, const char *prev_word,
                         char out_words[][64], float *out_probs, int top_n);
/* Gera uma sequencia de ate n_words palavras a partir de seed_word. */
void autoreg_generate(AutoReg *ar, const char *seed_word, int n_words,
                      char *out, int out_size);
unsigned int autoreg_pair_count(const AutoReg *ar);
#endif
