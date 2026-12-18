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

/* Trigrama: as DUAS palavras anteriores preveem a proxima. Quando
 * o trigrama nunca foi visto, a previsao cai para o bigrama
 * (backoff). Sem ele, "dorme" nao distingue "o gato dorme no
 * sofá" de "o cachorro dorme na cama". */
typedef struct {
    unsigned long prev2_id;
    unsigned long prev_id;
    unsigned long next_id;
    unsigned long count;
} WordTrigram;

typedef struct {
    WordBigram *pairs;
    unsigned int count;
    unsigned int capacity;
    WordTrigram *triples;
    unsigned int triple_count;
    unsigned int triple_capacity;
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
/* Treina bigramas e trigramas de cada frase separadamente. Ponto,
 * !, ?, ; e quebras de linha fecham uma sequencia: nenhuma transicao
 * e aprendida entre o fim de uma frase e o inicio da seguinte. */
void autoreg_train_text(AutoReg *ar, const char *text);
/* Preve as proximas palavras mais provaveis apos prev_word.
 * Preenche out_words com ate top_n. Devolve quantos preencheu. */
int autoreg_predict_next(AutoReg *ar, const char *prev_word,
                         char out_words[][64], float *out_probs, int top_n);
/* Preve com as DUAS palavras anteriores (trigrama). Quando o
 * trigrama nunca foi visto (ou prev2_word e NULL/vazia), cai para
 * o bigrama (backoff). Mesma saida do autoreg_predict_next. */
int autoreg_predict_next2(AutoReg *ar, const char *prev2_word,
                          const char *prev_word, char out_words[][64],
                          float *out_probs, int top_n);
/* Preve SOMENTE com o trigrama (sem backoff): devolve 0 quando o
 * par (prev2, prev) nunca foi visto junto. A geracao usa ele a
 * partir do segundo passo: sem trigrama, a frase para em vez de
 * emendar duas frases diferentes pelo bigrama ("Comer arroz e
 * feijão é um animal."). */
int autoreg_predict_trigram(AutoReg *ar, const char *prev2_word,
                            const char *prev_word, char out_words[][64],
                            float *out_probs, int top_n);
/* Gera uma sequencia de ate n_words palavras a partir de seed_word. */
void autoreg_generate(AutoReg *ar, const char *seed_word, int n_words,
                      char *out, int out_size);
/* Esvazia os pares aprendidos (mantem a capacidade). Usado na carga
 * de checkpoint: o formato nao salva os bigramas, entao eles sao
 * reconstruidos do zero a partir dos episodios e fatos salvos. */
void autoreg_limpar(AutoReg *ar);
unsigned int autoreg_pair_count(const AutoReg *ar);
/* Quantos trigramas foram aprendidos (0 num cerebro so com
 * bigramas, ex.: carregado antes da 1.2.0 e ainda sem reconstrucao). */
unsigned int autoreg_triple_count(const AutoReg *ar);
/* Garante que o par prev->next exista com ao menos min_count
 * ocorrencias: se o par nao existe, cria com min_count; se existe
 * com menos, eleva ate min_count; nunca diminui uma contagem maior.
 * Serve para restaurar pares salvos (ex.: retomada de treino) sem
 * perder o que ja foi aprendido depois do salvamento. */
void autoreg_restore_pair(AutoReg *ar, const char *prev_word,
                          const char *next_word, unsigned long min_count);
#endif
