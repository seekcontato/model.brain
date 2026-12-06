/* energy_budget.c - Orcamento de energia (Etapa 7).
 * Controla quanto do orcamento total ja foi gasto e quanto resta,
 * com uma parte reservada que nao pode ser gasta. */
#include "metabolism/energy_budget.h"

#include <stddef.h>

EnergyBudget energy_budget_create(float total)
{
    EnergyBudget b;

    b.total = total < 0.0f ? 0.0f : total;
    b.used = 0.0f;
    b.reserved = 0.0f;
    return b;
}

int energy_budget_spend(EnergyBudget *b, float amount)
{
    if (b == NULL || amount < 0.0f) {
        return 0;
    }
    if (amount > energy_budget_remaining(b)) {
        return 0;
    }
    b->used += amount;
    return 1;
}

float energy_budget_remaining(const EnergyBudget *b)
{
    float restante;

    if (b == NULL) {
        return 0.0f;
    }
    restante = b->total - b->reserved - b->used;
    return restante < 0.0f ? 0.0f : restante;
}

void energy_budget_reset(EnergyBudget *b)
{
    if (b == NULL) {
        return;
    }
    b->used = 0.0f;
    b->reserved = 0.0f;
}
