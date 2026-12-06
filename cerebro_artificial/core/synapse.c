/* synapse.c - Implementacao da sinapse (Etapa 1).
 * Em pt-BR. Segue o contrato de core/synapse.h. */
#include "core/synapse.h"

#include <stddef.h>

/* Mantem um valor dentro de [min, max]. */
static float clamp_float(float v, float min, float max)
{
    if (v < min) {
        return min;
    }
    if (v > max) {
        return max;
    }
    return v;
}

Synapse synapse_create(unsigned long source_id, unsigned long target_id,
                       float weight)
{
    Synapse s;
    s.source_id = source_id;
    s.target_id = target_id;
    s.weight = clamp_float(weight, -1.0f, 1.0f);
    s.strength = 0.5f;
    s.learning_rate = 0.01f;
    s.activations = 0;
    s.active = 1;
    return s;
}

float synapse_strengthen(Synapse *s, float delta)
{
    if (s == NULL) {
        return 0.0f;
    }
    s->strength = clamp_float(s->strength + delta, 0.0f, 1.0f);
    return s->strength;
}

float synapse_weaken(Synapse *s, float delta)
{
    if (s == NULL) {
        return 0.0f;
    }
    s->strength = clamp_float(s->strength - delta, 0.0f, 1.0f);
    return s->strength;
}

void synapse_record_activation(Synapse *s)
{
    if (s == NULL) {
        return;
    }
    s->activations++;
}

void synapse_deactivate(Synapse *s)
{
    if (s == NULL) {
        return;
    }
    s->active = 0;
}
