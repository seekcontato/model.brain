/* neurogenesis.c - Nascimento de neuronios (Etapa 8).
 * A rede cresce quando a demanda por capacidade justifica a expansao. */
#include "learning/neurogenesis.h"

#include <stddef.h>

/* Estima a demanda por novos neuronios (0.0 a 1.0): alta quando muitos
 * neuronios estao saturados ou a rede nao representa bem os estimulos.
 * Demanda = fracao de neuronios vivos com ativacao acima de 0.8. */
float neurogenesis_demand(const NeuralNetwork *net)
{
    unsigned int i;
    unsigned int vivos = 0;
    unsigned int saturados = 0;

    if (net == NULL || net->neurons == NULL) {
        return 0.0f;
    }
    for (i = 0; i < net->neuron_count; i++) {
        if (!net->neurons[i].alive) {
            continue;
        }
        vivos++;
        if (net->neurons[i].activation > 0.8f) {
            saturados++;
        }
    }
    if (vivos == 0) {
        return 0.0f;
    }
    return (float)saturados / (float)vivos;
}

/* Cria um neuronio novo se a demanda justificar e houver capacidade.
 * Devolve o id do novo neuronio ou 0. */
unsigned long neurogenesis_maybe(NeuralNetwork *net, float demand_threshold,
                                 int specialization)
{
    Neuron *novo;
    unsigned long id;
    unsigned int i;

    if (net == NULL || net->neurons == NULL) {
        return 0;
    }
    if (neurogenesis_demand(net) < demand_threshold) {
        return 0;
    }
    if (net->neuron_count >= net->neuron_capacity) {
        return 0;
    }
    if (net->next_neuron_id == 0) {
        /* Rede montada sem contador: usa o maior id existente + 1. */
        unsigned long maior = 0;
        for (i = 0; i < net->neuron_count; i++) {
            if (net->neurons[i].id > maior) {
                maior = net->neurons[i].id;
            }
        }
        id = maior + 1;
    } else {
        id = net->next_neuron_id;
    }
    novo = &net->neurons[net->neuron_count];
    novo->id = id;
    novo->activation = 0.0f;
    novo->potential = 0.0f;
    novo->energy = 1.0f;
    novo->importance = 0.5f;
    novo->age = 0;
    novo->region_id = net->id;
    novo->alive = 1;
    novo->plasticity = 0.8f;
    novo->specialization = specialization;
    net->neuron_count++;
    net->next_neuron_id = id + 1;
    return id;
}
