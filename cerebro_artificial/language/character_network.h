/* character_network.h - Rede de caracteres (Etapa 2).
 * Aprende sequencias de caracteres (bigramas de IDs Breg). */
#ifndef CEREBRO_CHARACTER_NETWORK_H
#define CEREBRO_CHARACTER_NETWORK_H

#include "language/breg_alphabet.h"

typedef struct {
    unsigned long transitions[BREG_ALPHABET_SIZE][BREG_ALPHABET_SIZE];
    unsigned long totals[BREG_ALPHABET_SIZE];
    unsigned long total_chars;
} CharNetwork;

CharNetwork *charnet_create(void);
void charnet_destroy(CharNetwork *cn);
/* Treina a rede com um texto (codifica em IDs Breg e conta transicoes). */
void charnet_train_text(CharNetwork *cn, const char *text);
/* Preve os proximos caracteres mais provaveis apos prev_id.
 * Preenche top_ids/top_probs com ate top_n. Devolve quantos preencheu. */
int charnet_predict_next(const CharNetwork *cn, int prev_id,
                         int *top_ids, float *top_probs, int top_n);
/* Quantas vezes a transicao from -> to foi vista. */
unsigned long charnet_transition_count(const CharNetwork *cn, int from, int to);
#endif
