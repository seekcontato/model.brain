/* geracao.h - Resposta generativa: compor frases com as palavras
 * que o cerebro ja aprendeu.
 *
 * O cerebro responde como modelo autorregressivo (1.2.0): a
 * resposta e GERADA palavra por palavra com o preditor (bigrama no
 * primeiro passo, trigrama depois — sem trigrama a frase para, em
 * vez de emendar duas frases diferentes), a partir das palavras da
 * pergunta e da melhor lembranca, que entra como GUIA (sementes
 * extras) em vez de entregar a resposta pronta. Gera um candidato
 * por semente e escolhe o melhor — o mais proximo do guia (mais
 * palavras em comum com a lembranca); em empate, a frase valida
 * mais longa; depois, a de maior confianca media. A frase gerada
 * nunca termina numa palavra de funcao (o corte volta ate a ultima
 * palavra de conteudo; se restarem menos de 3 palavras, a geracao
 * falha). So palavras de conteudo viram semente: pronomes como
 * "voce" puxavam cadeias sem relacao com a pergunta. Sementes
 * resolvem por radical ("funcionar" usa "funciona"). Limite de 20
 * palavras.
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

/* Gera uma frase a partir das palavras de conteudo da pergunta
 * (sementes) e da melhor lembranca (guia, pode ser NULL): avalia
 * um candidato por semente e escolhe o melhor (frase valida mais
 * longa apos o corte do fim; em empate, maior confianca media).
 * Devolve 1 e escreve a frase em out (primeira letra maiuscula,
 * ponto final, nunca terminando numa palavra de funcao) se
 * conseguiu compor uma frase com ao menos GERACAO_MIN_PALAVRAS
 * palavras; 0 se nao ha continuacao conhecida, se a pergunta fala
 * de assunto desconhecido, ou se a geracao degenerou (loop,
 * repeticao) ou so terminaria em palavra de funcao. Nesse caso o
 * chamador cai na melhor lembranca e, sem ela, no "nao sei". */
int geracao_responder_guiada(AutoReg *ar, const char *pergunta,
                             const char *guia, char *out,
                             size_t out_size);

/* Gera uma frase so com as palavras da pergunta (sem guia). Mesmo
 * contrato de geracao_responder_guiada com guia NULL. */
int geracao_responder(AutoReg *ar, const char *pergunta,
                      char *out, size_t out_size);

#endif
