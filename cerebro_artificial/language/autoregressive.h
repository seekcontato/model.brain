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
/* Divide o texto em palavras (letras apenas, em minusculas, com
 * acentos). Mesma tokenizacao do treino: a geracao usa ela para
 * tirar as sementes da pergunta. Devolve a quantidade (ate
 * max_words). */
int autoreg_dividir_palavras(const char *text, char words[][64],
                             int max_words);
/* Treina com um texto: aprende os bigramas de palavras. */
void autoreg_train_text(AutoReg *ar, const char *text);
/* Preve as proximas palavras mais provaveis apos prev_word.
 * Preenche out_words com ate top_n. Devolve quantos preencheu. */
int autoreg_predict_next(AutoReg *ar, const char *prev_word,
                         char out_words[][64], float *out_probs, int top_n);
/* Gera uma sequencia de ate n_words palavras a partir de seed_word. */
void autoreg_generate(AutoReg *ar, const char *seed_word, int n_words,
                      char *out, int out_size);
/* Esvazia os pares aprendidos (mantem a capacidade). Usado na carga
 * de checkpoint: o formato nao salva os bigramas, entao eles sao
 * reconstruidos do zero a partir dos episodios e fatos salvos. */
void autoreg_limpar(AutoReg *ar);
unsigned int autoreg_pair_count(const AutoReg *ar);
/* Garante que o par prev->next exista com ao menos min_count
 * ocorrencias: se o par nao existe, cria com min_count; se existe
 * com menos, eleva ate min_count; nunca diminui uma contagem maior.
 * Serve para restaurar pares salvos (ex.: retomada de treino) sem
 * perder o que ja foi aprendido depois do salvamento. */
void autoreg_restore_pair(AutoReg *ar, const char *prev_word,
                          const char *next_word, unsigned long min_count);
#endif
