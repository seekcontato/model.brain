/* syntax_network.h - Rede sintatica (Etapa 2).
 * Aprende estruturas de frases do portugues. */
#ifndef CEREBRO_SYNTAX_NETWORK_H
#define CEREBRO_SYNTAX_NETWORK_H

/* Divide uma frase em palavras (separa por espaco/pontuacao).
 * Devolve a quantidade de palavras (ate max_words). */
int syntax_split_words(const char *sentence, char words[][64], int max_words);
/* Verifica se a frase tem estrutura minima (2+ palavras). Devolve 1 se ok. */
int syntax_check_phrase(const char *sentence);
/* Monta uma frase simples "sujeito verbo objeto" a partir das partes. */
void syntax_build_sentence(const char *subject, const char *verb,
                           const char *object, char *out, int out_size);
#endif
