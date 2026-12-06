/* test_neurons.c - Testes da Etapa 1: neuronio, sinapse, rede, regiao e
 * agendador. Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/neuron.h"
#include "core/synapse.h"
#include "core/neural_network.h"
#include "core/neural_region.h"
#include "core/scheduler.h"

static unsigned int testes_passaram = 0;
static unsigned int testes_total = 0;

/* Registra um teste: conta como passado se a condicao for verdadeira. */
#define TESTE(cond) do { \
    testes_total++; \
    if (cond) { \
        testes_passaram++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); \
    } \
} while (0)

/* ---------- Neuronio ---------- */

static void teste_neuronio_criar_ativar(void)
{
    Neuron n = neuron_create(42, 3);
    TESTE(n.id == 42);
    TESTE(n.region_id == 3);
    TESTE(n.alive == 1);
    TESTE(n.activation == 0.0f);
    TESTE(n.potential == 0.0f);
    TESTE(n.energy == 1.0f);
    TESTE(n.age == 0);
    TESTE(n.specialization == SPEC_GERAL);
    TESTE(n.plasticity >= 0.0f && n.plasticity <= 1.0f);
    /* Disparo: ativacao inicial 0 nao dispara. */
    TESTE(neuron_fired(&n) == 0);
}

static void teste_neuronio_receber_integrar(void)
{
    Neuron n = neuron_create(1, 0);
    neuron_receive(&n, 1.0f);
    TESTE(n.potential == 1.0f);
    TESTE(n.activation == 0.0f); /* so muda ao integrar */
    neuron_integrate(&n);
    /* tanh(1.0) ~= 0.7616 */
    TESTE(fabsf(n.activation - tanhf(1.0f)) < 0.0001f);
    TESTE(n.activation > 0.5f);
    TESTE(neuron_fired(&n) == 1);
    /* Integrar gasta 0.01 de energia. */
    TESTE(fabsf(n.energy - 0.99f) < 0.0001f);
}

static void teste_neuronio_disparo(void)
{
    Neuron fraco = neuron_create(1, 0);
    Neuron forte = neuron_create(2, 0);
    neuron_receive(&fraco, 0.1f);
    neuron_integrate(&fraco);
    TESTE(neuron_fired(&fraco) == 0); /* tanh(0.1) ~= 0.0997 < 0.5 */
    neuron_receive(&forte, 2.0f);
    neuron_integrate(&forte);
    TESTE(neuron_fired(&forte) == 1); /* tanh(2.0) ~= 0.964 > 0.5 */
    /* Sinal negativo nao dispara. */
    Neuron negativo = neuron_create(3, 0);
    neuron_receive(&negativo, -2.0f);
    neuron_integrate(&negativo);
    TESTE(neuron_fired(&negativo) == 0);
    TESTE(negativo.activation < 0.0f);
}

static void teste_neuronio_envelhecimento(void)
{
    Neuron n = neuron_create(1, 0);
    int vivo;
    TESTE(neuron_age_tick(&n) == 1);
    TESTE(n.age == 1);
    /* Cada tick reduz a energia em 0.001. */
    TESTE(fabsf(n.energy - 0.999f) < 0.0001f);
    /* Energia quase zerada: o proximo tick mata. */
    n.energy = 0.001f;
    vivo = neuron_age_tick(&n);
    TESTE(vivo == 0);
    TESTE(n.alive == 0);
    TESTE(n.energy == 0.0f);
    TESTE(n.age == 2);
    /* Neuronio morto nao recebe sinal nem integra. */
    neuron_receive(&n, 5.0f);
    TESTE(n.potential == 0.0f);
    neuron_integrate(&n);
    TESTE(n.activation == 0.0f);
    TESTE(neuron_age_tick(&n) == 0);
    /* Descanso repoe energia de um neuronio vivo. */
    Neuron descansado = neuron_create(2, 0);
    descansado.energy = 0.5f;
    neuron_rest(&descansado, 0.3f);
    TESTE(fabsf(descansado.energy - 0.8f) < 0.0001f);
    neuron_rest(&descansado, 1.0f);
    TESTE(descansado.energy == 1.0f); /* nao passa de 1.0 */
}

static void teste_neuronio_especializacao(void)
{
    Neuron n = neuron_create(1, 0);
    n.plasticity = 0.8f;
    TESTE(neuron_change_specialization(&n, SPEC_MEMORIA) == 1);
    TESTE(n.specialization == SPEC_MEMORIA);
    /* Plasticidade baixa: nao muda. */
    n.plasticity = 0.2f;
    TESTE(neuron_change_specialization(&n, SPEC_MOTOR) == 0);
    TESTE(n.specialization == SPEC_MEMORIA);
    /* Limite exato 0.3: muda. */
    n.plasticity = 0.3f;
    TESTE(neuron_change_specialization(&n, SPEC_MOTOR) == 1);
    TESTE(n.specialization == SPEC_MOTOR);
}

/* ---------- Sinapse ---------- */

static void teste_sinapse(void)
{
    Synapse s = synapse_create(10, 20, 0.7f);
    float forca;
    TESTE(s.source_id == 10);
    TESTE(s.target_id == 20);
    TESTE(s.weight == 0.7f);
    TESTE(s.active == 1);
    TESTE(s.activations == 0);
    TESTE(s.strength >= 0.0f && s.strength <= 1.0f);
    /* Fortalecer. */
    forca = synapse_strengthen(&s, 0.2f);
    TESTE(fabsf(forca - 0.7f) < 0.0001f); /* 0.5 inicial + 0.2 */
    TESTE(s.strength == forca);
    /* Enfraquecer. */
    forca = synapse_weaken(&s, 0.3f);
    TESTE(fabsf(forca - 0.4f) < 0.0001f);
    /* Limites: nao passa de 1.0 nem abaixo de 0.0. */
    synapse_strengthen(&s, 5.0f);
    TESTE(s.strength == 1.0f);
    synapse_weaken(&s, 5.0f);
    TESTE(s.strength == 0.0f);
    /* Historico de ativacao. */
    synapse_record_activation(&s);
    synapse_record_activation(&s);
    TESTE(s.activations == 2);
    /* Desativar. */
    synapse_deactivate(&s);
    TESTE(s.active == 0);
    /* Peso fora do intervalo e limitado na criacao. */
    Synapse pesada = synapse_create(1, 2, 3.0f);
    TESTE(pesada.weight == 1.0f);
    Synapse negativa = synapse_create(1, 2, -3.0f);
    TESTE(negativa.weight == -1.0f);
}

/* ---------- Rede ---------- */

static void teste_rede_criar_adicionar(void)
{
    NeuralNetwork *net = network_create(1, "teste", 4);
    unsigned long a, b;
    TESTE(net != NULL);
    TESTE(net->id == 1);
    TESTE(strcmp(net->name, "teste") == 0);
    TESTE(net->neuron_count == 0);
    TESTE(net->synapse_count == 0);
    TESTE(network_alive_count(net) == 0);
    a = network_add_neuron(net, SPEC_LEXICAL);
    b = network_add_neuron(net, SPEC_SEMANTICO);
    TESTE(a != 0);
    TESTE(b != 0);
    TESTE(a != b);
    TESTE(net->neuron_count == 2);
    TESTE(network_alive_count(net) == 2);
    TESTE(network_find_neuron(net, a) != NULL);
    TESTE(network_find_neuron(net, a)->specialization == SPEC_LEXICAL);
    TESTE(network_find_neuron(net, 9999) == NULL);
    /* Crescimento alem da capacidade inicial. */
    {
        unsigned int i;
        for (i = 0; i < 10; i++) {
            TESTE(network_add_neuron(net, SPEC_GERAL) != 0);
        }
    }
    TESTE(net->neuron_count == 12);
    TESTE(network_alive_count(net) == 12);
    /* Sinapse com neuronio inexistente falha. */
    TESTE(network_add_synapse(net, a, 9999, 0.5f) == 0);
    TESTE(network_add_synapse(net, a, b, 0.8f) == 1);
    TESTE(net->synapse_count == 1);
    /* Sinapse duplicada falha. */
    TESTE(network_add_synapse(net, a, b, 0.5f) == 0);
    TESTE(network_find_synapse(net, a, b) != NULL);
    TESTE(network_find_synapse(net, b, a) == NULL);
    /* Injetar sinal. */
    TESTE(network_inject(net, a, 1.5f) == 1);
    TESTE(network_find_neuron(net, a)->potential == 1.5f);
    TESTE(network_inject(net, 9999, 1.0f) == 0);
    network_destroy(net);
}

static void teste_rede_propagacao(void)
{
    NeuralNetwork *net = network_create(1, "prop", 4);
    unsigned long origem = network_add_neuron(net, SPEC_GERAL);
    unsigned long destino = network_add_neuron(net, SPEC_GERAL);
    Neuron *d;
    network_add_synapse(net, origem, destino, 1.0f);
    /* Ativa a origem com sinal forte. */
    network_inject(net, origem, 2.0f);
    network_propagate(net);
    /* Origem integrou: tanh(2.0) ~= 0.964, disparou. */
    TESTE(neuron_fired(network_find_neuron(net, origem)) == 1);
    TESTE(network_fired_count(net) == 1);
    /* No mesmo passo a origem ainda tinha ativacao 0 ao transmitir, entao
     * o destino ainda nao recebeu nada. */
    d = network_find_neuron(net, destino);
    TESTE(d->potential == 0.0f);
    TESTE(d->activation == 0.0f);
    /* Passo seguinte: a origem ja ativa transmite
     * 0.964 * 1.0 (peso) * 0.5 (forca inicial) ~= 0.482 ao destino,
     * que integra no mesmo passo. */
    network_propagate(net);
    TESTE(fabsf(d->potential - 0.482f) < 0.01f);
    TESTE(fabsf(d->activation - tanhf(0.482f)) < 0.01f);
    TESTE(network_total_activation(net) > 0.0f);
    /* Sinapse desativada nao transmite mais. */
    {
        float potencial_antes;
        Synapse *s = network_find_synapse(net, origem, destino);
        synapse_deactivate(s);
        potencial_antes = d->potential;
        network_propagate(net);
        TESTE(d->potential == potencial_antes); /* nada novo chegou */
    }
    network_destroy(net);
}

static void teste_rede_propagacao_passo_a_passo(void)
{
    /* Confirma que o sinal atravessa a sinapse ativa e ativa o destino:
     * origem com ativacao alta -> destino recebe e dispara. */
    NeuralNetwork *net = network_create(1, "cadeia", 4);
    unsigned long a = network_add_neuron(net, SPEC_GERAL);
    unsigned long b = network_add_neuron(net, SPEC_GERAL);
    Synapse *s;
    network_add_synapse(net, a, b, 1.0f);
    s = network_find_synapse(net, a, b);
    synapse_strengthen(s, 0.5f); /* forca 0.5 -> 1.0 */
    /* Passo 1: origem recebe e integra (ativacao ~= 0.964). */
    network_inject(net, a, 2.0f);
    network_propagate(net);
    TESTE(network_find_neuron(net, a)->activation > 0.9f);
    /* Passo 2: origem ja ativa transmite 0.964*1*1 ao destino. */
    network_propagate(net);
    TESTE(network_find_neuron(net, b)->potential > 0.9f);
    TESTE(neuron_fired(network_find_neuron(net, b)) == 1);
    TESTE(network_fired_count(net) == 2);
    network_destroy(net);
}

static void teste_rede_snapshot(void)
{
    NeuralNetwork *net = network_create(1, "snap", 4);
    unsigned long a = network_add_neuron(net, SPEC_GERAL);
    unsigned long b = network_add_neuron(net, SPEC_GERAL);
    unsigned long c = network_add_neuron(net, SPEC_GERAL);
    unsigned int n = 0;
    float *snap;
    network_add_synapse(net, a, b, 0.6f);
    network_add_synapse(net, b, c, -0.4f);
    snap = network_snapshot_weights(net, &n);
    TESTE(snap != NULL);
    TESTE(n == 4); /* 2 floats por sinapse x 2 sinapses */
    TESTE(snap[0] == 0.6f);
    TESTE(snap[2] == -0.4f);
    /* Muda os pesos e restaura. */
    network_find_synapse(net, a, b)->weight = 0.1f;
    network_find_synapse(net, a, b)->strength = 0.1f;
    network_find_synapse(net, b, c)->weight = 0.9f;
    network_restore_weights(net, snap, n);
    TESTE(network_find_synapse(net, a, b)->weight == 0.6f);
    TESTE(network_find_synapse(net, b, c)->weight == -0.4f);
    TESTE(network_find_synapse(net, a, b)->strength == snap[1]);
    TESTE(network_find_synapse(net, b, c)->strength == snap[3]);
    free(snap);
    network_destroy(net);
    /* Rede sem sinapses: snapshot vazio. */
    {
        NeuralNetwork *vazia = network_create(2, "vazia", 2);
        unsigned int nv = 99;
        float *sv = network_snapshot_weights(vazia, &nv);
        TESTE(nv == 0);
        TESTE(sv == NULL);
        network_restore_weights(vazia, NULL, 0); /* nao pode falhar */
        network_destroy(vazia);
    }
}

/* ---------- Regiao ---------- */

static void teste_regiao(void)
{
    NeuralRegion *reg = region_create(1, "cortex");
    NeuralNetwork *n1 = network_create(10, "lexica", 4);
    NeuralNetwork *n2 = network_create(20, "memoria", 4);
    unsigned long a, b;
    TESTE(reg != NULL);
    TESTE(reg->network_count == 0);
    TESTE(region_add_network(reg, n1) == 1);
    TESTE(region_add_network(reg, n2) == 1);
    TESTE(region_add_network(reg, n1) == 0); /* duplicada */
    TESTE(reg->network_count == 2);
    TESTE(region_find_network(reg, 10) == n1);
    TESTE(region_find_network(reg, 20) == n2);
    TESTE(region_find_network(reg, 99) == NULL);
    a = network_add_neuron(n1, SPEC_LEXICAL);
    b = network_add_neuron(n2, SPEC_MEMORIA);
    TESTE(region_total_neurons(reg) == 2);
    TESTE(region_total_synapses(reg) == 0);
    network_add_synapse(n1, a, a, 0.5f); /* auto-sinapse so para contar */
    TESTE(region_total_synapses(reg) == 1);
    /* Comunicacao entre redes: sinal de a (rede 10) para b (rede 20). */
    TESTE(region_send_between(reg, 10, a, 20, b, 2.0f) == 1);
    TESTE(network_find_neuron(n2, b)->potential == 2.0f);
    /* Rede inexistente ou neuronio inexistente falham. */
    TESTE(region_send_between(reg, 10, a, 99, b, 1.0f) == 0);
    TESTE(region_send_between(reg, 10, 9999, 20, b, 1.0f) == 0);
    /* Propagar em todas as redes: b integra o sinal recebido. */
    region_propagate_all(reg);
    TESTE(network_find_neuron(n2, b)->activation > 0.9f);
    TESTE(neuron_fired(network_find_neuron(n2, b)) == 1);
    region_destroy(reg);
    network_destroy(n1);
    network_destroy(n2);
}

/* ---------- Agendador ---------- */

static int ordem_execucao[8];
static int ordem_indice = 0;

static void tarefa_registrar(void *arg)
{
    int valor = *(int *)arg;
    ordem_execucao[ordem_indice++] = valor;
}

static int contador_tarefas = 0;
static void tarefa_contar(void *arg)
{
    (void)arg;
    contador_tarefas++;
}

static void teste_scheduler(void)
{
    Scheduler *s = scheduler_create(4);
    int v1 = 1, v2 = 2, v3 = 3, v4 = 4, v5 = 5;
    unsigned int rodadas;
    TESTE(s != NULL);
    TESTE(scheduler_pending(s) == 0);
    TESTE(scheduler_submit(s, tarefa_registrar, &v1, "t1") == 1);
    TESTE(scheduler_submit(s, tarefa_registrar, &v2, "t2") == 1);
    TESTE(scheduler_submit(s, tarefa_registrar, &v3, "t3") == 1);
    TESTE(scheduler_pending(s) == 3);
    /* Fila cheia (capacidade 4): a 5a nao entra. */
    TESTE(scheduler_submit(s, tarefa_registrar, &v4, "t4") == 1);
    TESTE(scheduler_submit(s, tarefa_registrar, &v5, "t5") == 0);
    TESTE(scheduler_pending(s) == 4);
    rodadas = scheduler_run_all(s);
    TESTE(rodadas == 4);
    TESTE(scheduler_pending(s) == 0);
    /* Ordem FIFO preservada. */
    TESTE(ordem_indice == 4);
    TESTE(ordem_execucao[0] == 1);
    TESTE(ordem_execucao[1] == 2);
    TESTE(ordem_execucao[2] == 3);
    TESTE(ordem_execucao[3] == 4);
    /* Rodar fila vazia nao faz nada. */
    TESTE(scheduler_run_all(s) == 0);
    /* Fila circular: depois de esvaziar, aceita tarefas de novo. */
    TESTE(scheduler_submit(s, tarefa_contar, NULL, "c1") == 1);
    TESTE(scheduler_submit(s, tarefa_contar, NULL, "c2") == 1);
    TESTE(scheduler_run_all(s) == 2);
    TESTE(contador_tarefas == 2);
    /* Capacidade 0 usa padrao e aceita tarefas. */
    {
        Scheduler *padrao = scheduler_create(0);
        TESTE(padrao != NULL);
        TESTE(scheduler_submit(padrao, tarefa_contar, NULL, "p") == 1);
        TESTE(scheduler_run_all(padrao) == 1);
        scheduler_destroy(padrao);
    }
    scheduler_destroy(s);
}

int main(void)
{
    teste_neuronio_criar_ativar();
    teste_neuronio_receber_integrar();
    teste_neuronio_disparo();
    teste_neuronio_envelhecimento();
    teste_neuronio_especializacao();
    teste_sinapse();
    teste_rede_criar_adicionar();
    teste_rede_propagacao();
    teste_rede_propagacao_passo_a_passo();
    teste_rede_snapshot();
    teste_regiao();
    teste_scheduler();

    printf("Testes: %u/%u passaram\n", testes_passaram, testes_total);
    assert(testes_passaram == testes_total);
    if (testes_passaram == testes_total) {
        printf("TODOS OS TESTES PASSARAM\n");
        return 0;
    }
    printf("ALGUNS TESTES FALHARAM\n");
    return 1;
}
