/* breg_alphabet.h - Alfabeto Breg v1.0 (Etapa 2).
 * Base oficial de codificacao: 62 IDs, mantidos sem alteracao.
 *   0        espaco ' '
 *   1        quebra de linha '\n'
 *   2..12    pontuacao: . , ; : ! ? ' " ( ) -
 *   13..22   numeros '0'..'9'
 *   23..48   letras 'a'..'z'
 *   49..61   acentos: a a a a e e i o o o u u c
 *            (a agudo, a grave, a circunflexo, a til, e agudo, e
 *             circunflexo, i agudo, o agudo, o circunflexo, o til,
 *             u agudo, u trema, c cedilha)
 * Total: 2 + 11 + 10 + 26 + 13 = 62 IDs.
 * A entrada e UTF-8; caracteres fora do alfabeto nao tem ID (-1). */
#ifndef CEREBRO_BREG_ALPHABET_H
#define CEREBRO_BREG_ALPHABET_H

#define BREG_ALPHABET_SIZE 62
#define BREG_ID_SPACE 0
#define BREG_ID_NEWLINE 1

/* Codifica um caractere UTF-8 apontado por s. Em *consumed sai quantos
 * bytes o caractere ocupou. Devolve o ID (0..61) ou -1 se fora do alfabeto. */
int breg_encode_char(const char *s, int *consumed);
/* Codifica um texto UTF-8 em IDs. Devolve a quantidade de IDs escritos. */
int breg_encode_text(const char *text, int *ids, int max_ids);
/* Decodifica um ID em UTF-8 no buffer out. Devolve bytes escritos ou -1. */
int breg_decode_id(int id, char *out, int out_size);
/* Decodifica uma lista de IDs em texto UTF-8. Devolve bytes escritos ou -1. */
int breg_decode_ids(const int *ids, int n, char *out, int out_size);
/* Nome legivel do caractere do ID (ex.: "espaco", "letra a", "a agudo"). */
const char *breg_char_name(int id);
/* 1 se o ID e valido (0..61). */
int breg_is_valid_id(int id);
/* 1 se o ID e uma vogal (com ou sem acento). */
int breg_is_vowel_id(int id);
/* 1 se o ID e um caractere acentuado. */
int breg_is_accent_id(int id);

#endif
