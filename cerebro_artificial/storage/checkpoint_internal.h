#ifndef CEREBRO_CHECKPOINT_INTERNAL_H
#define CEREBRO_CHECKPOINT_INTERNAL_H

#include "storage/checkpoint.h"

/* Uso interno/teste controlado: requer que o chamador já mantenha
 * brain->lock. A API pública checkpoint_load() adquire o lock por si. */
int checkpoint_load_locked(Brain *brain, const char *dir);

#endif
