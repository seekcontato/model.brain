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
/* Reconstrói os bigramas e trigramas autorregressivos a partir dos
 * episodios do cerebro (o checkpoint nao os salva). So e chamada
 * pelo dialogo, preguiçosamente, quando a geracao precisa do
 * preditor e ele esta vazio — nunca na carga: reconstruir a cada
 * brain_load somaria +1 aos bigramas a cada retomada de treino e
 * quebraria a igualdade entre treino direto e treino em etapas. */
void checkpoint_reconstruir_bigramas(Brain *brain);
#endif
