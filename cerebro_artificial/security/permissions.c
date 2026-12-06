/* permissions.c - Permissoes do cerebro (Etapa 10).
 * Implementacao trivial conforme security/permissions.h.
 * Em pt-BR. */
#include "security/permissions.h"

#include <stddef.h>

/* Permissoes padrao (tudo permitido, dentro dos limites). */
Permissions permissions_default(void)
{
    Permissions p;

    p.allow_growth = 1;
    p.allow_intentions = 1;
    p.allow_learning = 1;
    p.allow_forgetting = 1;
    return p;
}

/* 1 se o crescimento neural esta permitido. */
int permissions_check_growth(const Permissions *p)
{
    if (p == NULL) {
        return 0;
    }
    return p->allow_growth ? 1 : 0;
}
