/* morphology.h - Rede morfologica (Etapa 2).
 * Aprende silabas, prefixos, sufixos e radicais do portugues. */
#ifndef CEREBRO_MORPHOLOGY_H
#define CEREBRO_MORPHOLOGY_H

#include <stddef.h>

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
/* Radical para COMPARACAO (busca e geracao): dobra os acentos,
 * tira o plural (-s) e remove flexoes verbais e nominais
 * (-ar/-er/-ir/-or, -ando/-endo/-indo, -ado/-ido, -ei/-ou, -am/-em,
 * -a/-o/-e). Palavras com menos de 4 caracteres voltam intactas:
 * "o", "é" e "eu" nao tem radical util. O radical serve para
 * comparar, nao para exibir: a resposta mostra a palavra original
 * aprendida. Limite honesto: o corte e simples e pode colapsar
 * palavras diferentes com o mesmo inicio ("casa"/"caso" viram
 * "cas"); por isso a comparacao por radical soma com a igualdade
 * exata, nunca a substitui. */
void morph_radical(const char *word, char *out, int out_size);
/* 1 se as palavras tem o mesmo radical (ambas com 4+ caracteres e
 * radical com 3+ caracteres). Ex.: funcionar/funciona/funciono,
 * gato/gatos, dorme/dormem. */
int morph_mesmo_radical(const char *a, const char *b);
/* Expande abreviacoes comuns de internet em pt-BR na entrada, por
 * palavra inteira: vc->você, tb->também, pq->porque, q->que,
 * td->tudo, hj->hoje, blz->beleza, obg->obrigado, vlw->valeu,
 * pf->por favor. O resto do texto passa intacto. */
void morph_expandir_abreviacoes(const char *texto, char *out,
                                size_t out_size);
/* 1 se a palavra parece terminar como verbo no infinitivo (-ar/-er/-ir). */
int morph_is_infinitive(const char *word);
#endif
