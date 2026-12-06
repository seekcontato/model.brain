/* morphology.h - Rede morfologica (Etapa 2).
 * Aprende silabas, prefixos, sufixos e radicais do portugues. */
#ifndef CEREBRO_MORPHOLOGY_H
#define CEREBRO_MORPHOLOGY_H

/* Divide uma palavra em silabas (regra simples por grupos de vogais).
 * Preenche syllables com ate max_syllables entradas. Devolve a quantidade. */
int morph_split_syllables(const char *word, char syllables[][16],
                          int max_syllables);
/* Copia os primeiros n caracteres da palavra para out. */
void morph_prefix(const char *word, int n, char *out, int out_size);
/* Copia os ultimos n caracteres da palavra para out. */
void morph_suffix(const char *word, int n, char *out, int out_size);
/* Extrai o radical removendo sufixos comuns do portugues
 * (-ar, -er, -ir, -ando, -endo, -indo, -cao, -mente, -inho, -zinho, -a, -o, -e, -s). */
void morph_stem(const char *word, char *out, int out_size);
/* 1 se a palavra parece terminar como verbo no infinitivo (-ar/-er/-ir). */
int morph_is_infinitive(const char *word);
#endif
