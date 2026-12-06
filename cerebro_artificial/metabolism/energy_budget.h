/* energy_budget.h - Orcamento de energia (Etapa 7). */
#ifndef CEREBRO_ENERGY_BUDGET_H
#define CEREBRO_ENERGY_BUDGET_H

typedef struct {
    float total;
    float used;
    float reserved;
} EnergyBudget;

EnergyBudget energy_budget_create(float total);
int energy_budget_spend(EnergyBudget *b, float amount);
float energy_budget_remaining(const EnergyBudget *b);
void energy_budget_reset(EnergyBudget *b);
#endif
