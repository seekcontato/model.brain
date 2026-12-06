/* neuron.c - Implementacao do neuronio individual (Etapa 1).
 * Em pt-BR. Segue o contrato de core/neuron.h. */
#include "core/neuron.h"

#include <math.h>
#include <stddef.h>

Neuron neuron_create(unsigned long id, unsigned int region_id)
{
    Neuron n;
    n.id = id;
    n.activation = 0.0f;
    n.potential = 0.0f;
    n.energy = 1.0f;
    n.importance = 0.5f;
    n.age = 0;
    n.region_id = region_id;
    n.alive = 1;
    n.plasticity = 0.5f;
    n.specialization = SPEC_GERAL;
    return n;
}

void neuron_receive(Neuron *n, float signal)
{
    if (n == NULL || !n->alive) {
        return;
    }
    n->potential += signal;
}

void neuron_integrate(Neuron *n)
{
    if (n == NULL || !n->alive) {
        return;
    }
    /* Ativacao = tanh do potencial acumulado. */
    n->activation = tanhf(n->potential);
    /* Integrar custa um pouco de energia. */
    n->energy -= 0.01f;
    if (n->energy <= 0.0f) {
        n->energy = 0.0f;
        n->alive = 0;
    }
}

int neuron_fired(const Neuron *n)
{
    if (n == NULL || !n->alive) {
        return 0;
    }
    return n->activation > 0.5f;
}

int neuron_age_tick(Neuron *n)
{
    if (n == NULL || !n->alive) {
        return 0;
    }
    n->age++;
    n->energy -= 0.001f;
    if (n->energy <= 0.0f) {
        n->energy = 0.0f;
        n->alive = 0;
        return 0;
    }
    return 1;
}

int neuron_change_specialization(Neuron *n, int new_spec)
{
    if (n == NULL || !n->alive) {
        return 0;
    }
    /* So muda se a plasticidade for suficiente. */
    if (n->plasticity < 0.3f) {
        return 0;
    }
    n->specialization = new_spec;
    return 1;
}

void neuron_rest(Neuron *n, float amount)
{
    if (n == NULL || !n->alive) {
        return;
    }
    n->energy += amount;
    if (n->energy > 1.0f) {
        n->energy = 1.0f;
    }
    if (n->energy < 0.0f) {
        n->energy = 0.0f;
    }
}
