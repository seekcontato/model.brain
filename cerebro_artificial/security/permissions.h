/* permissions.h - Permissoes do cerebro (Etapa 10/19 do plano). */
#ifndef CEREBRO_PERMISSIONS_H
#define CEREBRO_PERMISSIONS_H

typedef struct {
    int allow_growth;      /* pode criar neuronios novos */
    int allow_intentions;  /* pode criar intencoes autonomas */
    int allow_learning;    /* pode aprender continuamente */
    int allow_forgetting;  /* pode esquecer/podar */
} Permissions;

/* Permissoes padrao (tudo permitido, dentro dos limites). */
Permissions permissions_default(void);
/* 1 se o crescimento neural esta permitido. */
int permissions_check_growth(const Permissions *p);
#endif
