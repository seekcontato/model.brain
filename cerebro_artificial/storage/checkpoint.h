/* checkpoint.h - Checkpoints do cerebro inteiro (Etapa 10). */
#ifndef CEREBRO_CHECKPOINT_H
#define CEREBRO_CHECKPOINT_H

typedef struct Brain Brain;

/* Salva um checkpoint completo do cerebro no diretorio dir, mantendo
 * brain->lock durante o snapshot. Nao drena a fila de aprendizado; use
 * brain_save para a barreira transacional. Nao chame com brain->lock retido.
 * Devolve 1 se ok. */
int checkpoint_save(Brain *brain, const char *dir);
/* Carrega e substitui o estado do cerebro sob brain->lock, sincronizando com
 * o worker. Na troca, experiências ainda na fila são descartadas e lotes já
 * destacados da geração anterior são invalidados; submissões enfileiradas após
 * a troca aprendem no estado carregado. Nao chame com brain->lock retido.
 * Devolve 1 se ok. */
int checkpoint_load(Brain *brain, const char *dir);
/* Reconstrói os bigramas e trigramas autorregressivos a partir dos
 * episodios do cerebro (o checkpoint nao os salva). A carga limpa o
 * preditor antigo e chama esta funcao para reconstruir do zero; o
 * dialogo tambem a usa como fallback se o preditor estiver vazio. */
void checkpoint_reconstruir_bigramas(Brain *brain);
#endif
