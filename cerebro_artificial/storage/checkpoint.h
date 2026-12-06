/* checkpoint.h - Checkpoints do cerebro inteiro (Etapa 10). */
#ifndef CEREBRO_CHECKPOINT_H
#define CEREBRO_CHECKPOINT_H

typedef struct Brain Brain;

/* Salva um checkpoint completo do cerebro no diretorio dir.
 * Devolve 1 se ok. */
int checkpoint_save(Brain *brain, const char *dir);
/* Carrega um checkpoint do diretorio dir para o cerebro.
 * Devolve 1 se ok. */
int checkpoint_load(Brain *brain, const char *dir);
#endif
