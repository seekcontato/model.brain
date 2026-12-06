/* geracao.h - Resposta generativa: compor frases com as palavras
 * que o cerebro ja aprendeu.
 *
 * Quando nenhuma lembranca passa do limiar, o cerebro tenta GERAR
 * uma resposta com o preditor autorregressivo (bigramas aprendidos
 * de textos): usa as palavras da pergunta como semente e segue a
 * continuacao mais provavel (gulosa), ate 20 palavras.
 *
 * Limites honestos: o gerador so repete sequencias que ja viu. Ele
 * pode compor uma frase plausivel mas com o sentido errado (ex.:
 * responder com a continuacao de outra frase). Por isso a geracao
 * so acontece quando a pergunta nao tem palavra de conteudo
 * desconhecida: se o assunto e desconhecido, o cerebro continua
 * dizendo "nao sei" em vez de inventar. */
#ifndef CEREBRO_GERACAO_H
#define CEREBRO_GERACAO_H

#include "language/autoregressive.h"

#include <stddef.h>

/* Maximo de palavras de uma resposta gerada (inclui a semente). */
#define GERACAO_MAX_PALAVRAS 20
/* Minimo de palavras para a frase gerada valer como resposta. */
#define GERACAO_MIN_PALAVRAS 3
/* Confianca minima da proxima palavra para continuar gerando:
 * abaixo disso a previsao esta difusa demais e a frase para. */
#define GERACAO_CONFIANCA_MIN 0.10f

/* Gera uma frase a partir das palavras da pergunta (sementes).
 * Devolve 1 e escreve a frase em out (primeira letra maiuscula,
 * ponto final) se conseguiu compor uma frase com ao menos
 * GERACAO_MIN_PALAVRAS palavras; 0 se nao ha continuacao
 * conhecida, se a pergunta fala de assunto desconhecido, ou se a
 * geracao degenerou (loop, repeticao). Nesse caso o chamador cai
 * no "nao sei" de sempre. */
int geracao_responder(AutoReg *ar, const char *pergunta,
                      char *out, size_t out_size);

#endif
