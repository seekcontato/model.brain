/* character_network.c - Rede de caracteres (Etapa 2).
 * Aprende sequencias de caracteres como bigramas de IDs Breg:
 * conta quantas vezes cada par (anterior -> proximo) aparece. */
#include "language/character_network.h"

#include <stdlib.h>
#include <string.h>

CharNetwork *charnet_create(void) {
    CharNetwork *cn = (CharNetwork *)calloc(1, sizeof(CharNetwork));
    return cn;
}

void charnet_destroy(CharNetwork *cn) {
    free(cn);
}

void charnet_train_text(CharNetwork *cn, const char *text) {
    int ids[1024];
    int n = 0;
    int i = 0;

    if (cn == NULL || text == NULL) {
        return;
    }
    n = breg_encode_text(text, ids, 1024);
    for (i = 0; i < n; i++) {
        cn->total_chars++;
        if (i + 1 < n) {
            cn->transitions[ids[i]][ids[i + 1]]++;
            cn->totals[ids[i]]++;
        }
    }
}

int charnet_predict_next(const CharNetwork *cn, int prev_id,
                         int *top_ids, float *top_probs, int top_n) {
    int order[BREG_ALPHABET_SIZE];
    int i = 0;
    int j = 0;
    int filled = 0;

    if (cn == NULL || top_ids == NULL || top_probs == NULL || top_n <= 0) {
        return 0;
    }
    if (!breg_is_valid_id(prev_id) || cn->totals[prev_id] == 0) {
        return 0;
    }
    for (i = 0; i < BREG_ALPHABET_SIZE; i++) {
        order[i] = i;
    }
    /* Ordenacao simples por contagem decrescente (estavel nos empates:
     * so troca quando a contagem e estritamente maior). */
    for (i = 0; i < BREG_ALPHABET_SIZE; i++) {
        for (j = i + 1; j < BREG_ALPHABET_SIZE; j++) {
            if (cn->transitions[prev_id][order[j]] >
                cn->transitions[prev_id][order[i]]) {
                int tmp = order[i];
                order[i] = order[j];
                order[j] = tmp;
            }
        }
    }
    for (i = 0; i < BREG_ALPHABET_SIZE && filled < top_n; i++) {
        unsigned long count = cn->transitions[prev_id][order[i]];
        if (count == 0) {
            break;
        }
        top_ids[filled] = order[i];
        top_probs[filled] =
            (float)count / (float)cn->totals[prev_id];
        filled++;
    }
    return filled;
}

unsigned long charnet_transition_count(const CharNetwork *cn, int from,
                                       int to) {
    if (cn == NULL || !breg_is_valid_id(from) || !breg_is_valid_id(to)) {
        return 0;
    }
    return cn->transitions[from][to];
}
