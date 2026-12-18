/* test_learning.c - Testes das Etapas 4, 5, 6, 7, 8, 9:
 * cognicao, aprendizado e metabolismo.
 *
 * Nota: os arquivos .c de core, language e memory ainda nao
 * existem neste diretorio (so os headers). Por isso os testes montam
 * as estruturas (NeuralNetwork, SemanticNet, AssociativeMemory)
 * diretamente pelos campos publicos dos headers, sem chamar as
 * funcoes de criacao do nucleo. Quando os .c de core existirem, estes
 * testes passam a poder usar network_create() etc.
 */
#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/neural_network.h"
#include "core/neuron.h"
#include "cognition/verbal_thought.h"
#include "cognition/internal_thought.h"
#include "cognition/reasoning.h"
#include "cognition/planning.h"
#include "cognition/intention.h"
#include "cognition/association.h"
#include "cognition/self_correction.h"
#include "learning/experience.h"
#include "learning/plasticity.h"
#include "learning/neurogenesis.h"
#include "learning/neural_death.h"
#include "learning/continuous_learning.h"
#include "metabolism/cognitive_metabolism.h"
#include "metabolism/energy_budget.h"
#include "metabolism/activity_control.h"

static int total_testes = 0;
static int testes_ok = 0;

#define CHECK(cond) do { \
    total_testes++; \
    assert(cond); \
    testes_ok++; \
} while (0)

#define SECAO(nome) printf("\n[TESTE] %s\n", nome)

/* ---------- Montagem manual de redes (sem os .c de core) ---------- */

static NeuralNetwork *montar_rede(unsigned int capacidade)
{
    NeuralNetwork *net = calloc(1, sizeof *net);

    assert(net != NULL);
    net->id = 1;
    snprintf(net->name, sizeof net->name, "rede-teste");
    net->neuron_capacity = capacidade;
    net->neurons = calloc(capacidade, sizeof *net->neurons);
    assert(net->neurons != NULL);
    net->synapse_capacity = capacidade;
    net->synapses = calloc(capacidade, sizeof *net->synapses);
    assert(net->synapses != NULL);
    net->neuron_count = 0;
    net->synapse_count = 0;
    net->next_neuron_id = 1;
    return net;
}

static unsigned long adicionar_neuronio(NeuralNetwork *net, float ativacao,
                                        float importancia)
{
    Neuron *n = &net->neurons[net->neuron_count];

    n->id = net->next_neuron_id++;
    n->activation = ativacao;
    n->potential = 0.0f;
    n->energy = 1.0f;
    n->importance = importancia;
    n->age = 0;
    n->region_id = net->id;
    n->alive = 1;
    n->plasticity = 0.8f;
    n->specialization = SPEC_GERAL;
    net->neuron_count++;
    return n->id;
}

static void adicionar_sinapse(NeuralNetwork *net, unsigned long origem,
                              unsigned long destino, float peso)
{
    Synapse *s = &net->synapses[net->synapse_count];

    s->source_id = origem;
    s->target_id = destino;
    s->weight = peso;
    s->strength = 0.5f;
    s->learning_rate = 0.1f;
    s->activations = 0;
    s->active = 1;
    net->synapse_count++;
}

static void destruir_rede(NeuralNetwork *net)
{
    if (net == NULL) {
        return;
    }
    free(net->neurons);
    free(net->synapses);
    free(net);
}

static void dormir_ms(long ms)
{
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};

    nanosleep(&ts, NULL);
}

typedef struct {
    LearningEngine *engine;
    pthread_mutex_t lock;
    pthread_cond_t ready;
    int started;
    int finished;
    int accepted;
} SubmissionAttempt;

static void *submeter_em_thread(void *argument)
{
    SubmissionAttempt *attempt = argument;

    pthread_mutex_lock(&attempt->lock);
    attempt->started = 1;
    pthread_cond_signal(&attempt->ready);
    pthread_mutex_unlock(&attempt->lock);

    attempt->accepted = learning_submit_experience(
        attempt->engine, "fila neutra", EXP_INTERACTION, 1.0f, 20);

    pthread_mutex_lock(&attempt->lock);
    attempt->finished = 1;
    pthread_cond_signal(&attempt->ready);
    pthread_mutex_unlock(&attempt->lock);
    return NULL;
}

static int contem(const char *texto, const char *trecho)
{
    return strstr(texto, trecho) != NULL;
}

static unsigned long neuronio_do_token(const LearningEngine *le,
                                       const char *token)
{
    unsigned int i;

    for (i = 0; i < le->binding_count; i++) {
        if (strcmp(le->bindings[i].token, token) == 0) {
            return le->bindings[i].neuron_id;
        }
    }
    return 0;
}

static int negar_crescimento(void *context, unsigned int novos_neuronios,
                             unsigned int novas_sinapses,
                             unsigned int novos_bindings)
{
    (void)context;
    (void)novos_neuronios;
    (void)novas_sinapses;
    (void)novos_bindings;
    return 0;
}

/* ------------------------------- main ------------------------------- */

int main(void)
{
    /* ----- 1. Plasticidade hebbiana ----- */
    SECAO("plasticidade hebbiana");
    {
        NeuralNetwork *net = montar_rede(8);
        unsigned long n1 = adicionar_neuronio(net, 0.9f, 0.8f);
        unsigned long n2 = adicionar_neuronio(net, 0.9f, 0.8f);
        unsigned long n3 = adicionar_neuronio(net, 0.0f, 0.2f);
        unsigned long n4 = adicionar_neuronio(net, 0.9f, 0.8f);
        float forca_antes;
        float forca_depois;
        float peso_negativo_antes;
        float forca_inativa_antes;
        float peso_inativo_antes;
        unsigned int ativacoes_inativas_antes;

        adicionar_sinapse(net, n1, n2, 0.5f);
        adicionar_sinapse(net, n1, n3, 0.5f);
        adicionar_sinapse(net, n1, n4, -0.5f);
        forca_antes = net->synapses[0].strength;
        plasticity_hebbian(net, n1, n2, 0.2f);
        CHECK(net->synapses[0].strength > forca_antes);
        CHECK(net->synapses[0].strength <= 0.7f + 0.001f);
        /* Pares ativos juntos se fortalecem; par inativo enfraquece. */
        forca_antes = net->synapses[0].strength;
        forca_depois = net->synapses[1].strength;
        plasticity_apply(net, 0.1f);
        CHECK(net->synapses[0].strength > forca_antes);
        CHECK(net->synapses[1].strength < forca_depois);

        /* Recompensa negativa enfraquece pares coativos, sem aumentar
         * o módulo do peso nem reforçar pares inativos. */
        forca_antes = net->synapses[0].strength;
        peso_negativo_antes = net->synapses[2].weight;
        forca_inativa_antes = net->synapses[1].strength;
        peso_inativo_antes = net->synapses[1].weight;
        ativacoes_inativas_antes = net->synapses[1].activations;
        plasticity_apply(net, -0.1f);
        CHECK(net->synapses[0].strength < forca_antes);
        CHECK(net->synapses[0].weight >= 0.0f);
        CHECK(net->synapses[2].weight > peso_negativo_antes);
        CHECK(net->synapses[2].weight <= 0.0f);
        CHECK(net->synapses[1].strength == forca_inativa_antes);
        CHECK(net->synapses[1].weight == peso_inativo_antes);
        CHECK(net->synapses[1].activations == ativacoes_inativas_antes);

        /* Taxa zero é no-op inclusive para o contador de ativações. */
        ativacoes_inativas_antes = net->synapses[0].activations;
        forca_antes = net->synapses[0].strength;
        plasticity_apply(net, 0.0f);
        CHECK(net->synapses[0].strength == forca_antes);
        CHECK(net->synapses[0].activations == ativacoes_inativas_antes);
        destruir_rede(net);
    }

    /* ----- 2. Neurogenese ----- */
    SECAO("neurogenese");
    {
        NeuralNetwork *net = montar_rede(8);
        unsigned long novo_id;
        float demanda;

        adicionar_neuronio(net, 0.9f, 0.8f);
        adicionar_neuronio(net, 0.9f, 0.8f);
        adicionar_neuronio(net, 0.9f, 0.8f);
        adicionar_neuronio(net, 0.1f, 0.2f);
        demanda = neurogenesis_demand(net);
        CHECK(demanda > 0.7f); /* 3 de 4 saturados = 0.75 */
        novo_id = neurogenesis_maybe(net, 0.7f, SPEC_GERAL);
        CHECK(novo_id != 0);
        CHECK(net->neuron_count == 5);
        CHECK(net->neurons[4].alive == 1);
        CHECK(net->neurons[4].id == novo_id);
        destruir_rede(net);

        /* Demanda baixa: nenhum neuronio novo. */
        net = montar_rede(8);
        adicionar_neuronio(net, 0.1f, 0.5f);
        adicionar_neuronio(net, 0.2f, 0.5f);
        CHECK(neurogenesis_demand(net) < 0.7f);
        CHECK(neurogenesis_maybe(net, 0.7f, SPEC_GERAL) == 0);
        CHECK(net->neuron_count == 2);
        destruir_rede(net);
    }

    /* ----- 3. Poda / morte neural ----- */
    SECAO("poda neural (preserva o importante)");
    {
        NeuralNetwork *net = montar_rede(8);
        unsigned long importante;
        unsigned long descartavel;
        unsigned long ativo_fraco;
        unsigned int podados;

        importante = adicionar_neuronio(net, 0.05f, 0.9f);
        descartavel = adicionar_neuronio(net, 0.05f, 0.1f);
        ativo_fraco = adicionar_neuronio(net, 0.9f, 0.1f);
        CHECK(neural_death_evaluate(net, descartavel, 0.5f) == 1);
        CHECK(neural_death_evaluate(net, importante, 0.5f) == 0);
        CHECK(neural_death_evaluate(net, ativo_fraco, 0.5f) == 0);
        podados = neural_death_prune(net, 0.5f);
        CHECK(podados == 1);
        CHECK(net->neurons[0].alive == 1); /* importante preservado */
        CHECK(net->neurons[1].alive == 0); /* descartavel podado */
        CHECK(net->neurons[2].alive == 1); /* ativo preservado */
        (void)importante;
        (void)ativo_fraco;
        destruir_rede(net);
    }

    /* ----- 4. Aprendizado continuo ----- */
    SECAO("aprendizado continuo (sincrono e em 2o plano)");
    {
        NeuralNetwork *net = montar_rede(8);
        unsigned long n1 = adicionar_neuronio(net, 0.9f, 0.8f);
        unsigned long n2 = adicionar_neuronio(net, 0.9f, 0.8f);
        unsigned long n3 = adicionar_neuronio(net, 0.0f, 0.2f);
        unsigned long id_o;
        unsigned long id_cachorro;
        unsigned long id_gato;
        unsigned long id_peixe;
        LearningEngine *le;
        unsigned int aplicadas;
        float generic_strength_antes;
        float generic_weight_antes;
        unsigned int neurons_antes;
        unsigned int synapses_antes;
        unsigned int bindings_antes;
        char utf8_invalido[] = {'n', 'o', 'v', 'o', ' ', (char)0xFF, '\0'};
        char token_longo[129];
        char experiencia_longa[300];
        Synapse *aresta;

        adicionar_sinapse(net, n1, n2, 0.5f);
        adicionar_sinapse(net, n1, n3, 0.5f);
        generic_strength_antes = net->synapses[0].strength;
        generic_weight_antes = net->synapses[0].weight;
        le = learning_engine_create(net);
        CHECK(le != NULL);
        CHECK(learning_submit_experience(le, "o cachorro corre", EXP_FACT,
                                         1.0f, 1) == 1);
        CHECK(learning_submit_experience(le, "o gato dorme", EXP_FACT,
                                         0.5f, 2) == 1);
        CHECK(learning_submit_experience(le, "o peixe voa", EXP_FEEDBACK,
                                         -0.5f, 3) == 1);
        CHECK(experience_count(le->pending) == 3);
        CHECK(experience_feedback_count(le->pending) == 1);
        aplicadas = learning_apply_pending(le);
        CHECK(aplicadas == 3);
        CHECK(learning_learned_count(le) == 3);
        CHECK(experience_count(le->pending) == 0);
        /* Tokens distintos têm neurônios distintos; o artigo compartilhado
         * conserva um único vínculo explícito nas duas experiências. */
        id_o = neuronio_do_token(le, "o");
        id_cachorro = neuronio_do_token(le, "cachorro");
        id_gato = neuronio_do_token(le, "gato");
        id_peixe = neuronio_do_token(le, "peixe");
        CHECK(le->binding_count == 7);
        CHECK(id_o != 0 && id_cachorro != 0 && id_gato != 0 && id_peixe != 0);
        CHECK(id_o != id_cachorro && id_cachorro != id_gato &&
              id_gato != id_peixe && id_cachorro != id_peixe);
        aresta = network_find_synapse(net, id_o, id_cachorro);
        CHECK(aresta != NULL && aresta->strength > 0.549f);
        /* A experiência negativa posterior não altera a aresta exclusiva de
         * "o cachorro corre" nem conexões genéricas sem vínculo lexical. */
        aresta = network_find_synapse(net, id_cachorro,
                                      neuronio_do_token(le, "corre"));
        CHECK(aresta != NULL && aresta->strength > 0.549f);
        CHECK(net->synapses[0].strength == generic_strength_antes);
        CHECK(net->synapses[0].weight == generic_weight_antes);
        CHECK(net->synapses[1].strength == 0.5f);
        aresta = network_find_synapse(net, id_o, id_peixe);
        CHECK(aresta != NULL && aresta->strength < 0.5f);
        CHECK(network_find_synapse(net, neuronio_do_token(le, "corre"),
                                   id_gato) == NULL);

        /* Hipóteses, previsões, interações e recompensa zero são neutras. */
        generic_strength_antes = net->synapses[0].strength;
        CHECK(learning_submit_experience(le, "fato sem recompensa", EXP_FACT,
                                         0.0f, 6) == 1);
        CHECK(learning_submit_experience(le, "hipótese", EXP_HYPOTHESIS,
                                         1.0f, 7) == 1);
        CHECK(learning_submit_experience(le, "previsão", EXP_PREDICTION,
                                         1.0f, 8) == 1);
        CHECK(learning_submit_experience(le, "interação", EXP_INTERACTION,
                                         1.0f, 9) == 1);
        CHECK(learning_apply_pending(le) == 0);
        CHECK(learning_learned_count(le) == 3);
        CHECK(net->synapses[0].strength == generic_strength_antes);

        /* Um next_neuron_id obsoleto não pode reutilizar IDs existentes. */
        {
            unsigned long max_id = 0;
            unsigned int i;

            for (i = 0; i < net->neuron_count; i++) {
                if (net->neurons[i].id > max_id) {
                    max_id = net->neurons[i].id;
                }
            }
            net->next_neuron_id = 1;
            CHECK(learning_submit_experience(le, "coelho salta", EXP_FACT,
                                             1.0f, 14) == 1);
            CHECK(learning_apply_pending(le) == 1);
            id_cachorro = neuronio_do_token(le, "coelho");
            id_gato = neuronio_do_token(le, "salta");
            CHECK(id_cachorro > max_id && id_gato > max_id);
            CHECK(id_cachorro != id_gato);
            CHECK(learning_bindings_validate(net, le->bindings,
                                             le->binding_count) == 1);
        }

        /* UTF-8 inválido, token acima do limite e texto acima do buffer não
         * são normalizados, truncados nem parcialmente associados. */
        neurons_antes = net->neuron_count;
        synapses_antes = net->synapse_count;
        bindings_antes = le->binding_count;
        CHECK(learning_submit_experience(le, utf8_invalido, EXP_FACT,
                                         1.0f, 10) == 1);
        CHECK(learning_apply_pending(le) == 0);
        memset(token_longo, 'x', sizeof token_longo - 1u);
        token_longo[sizeof token_longo - 1u] = '\0';
        CHECK(learning_submit_experience(le, token_longo, EXP_FACT,
                                         1.0f, 11) == 1);
        CHECK(learning_apply_pending(le) == 0);
        memset(experiencia_longa, 'x', sizeof experiencia_longa - 1u);
        experiencia_longa[sizeof experiencia_longa - 1u] = '\0';
        CHECK(learning_submit_experience(le, experiencia_longa, EXP_FACT,
                                         1.0f, 12) == 0);
        CHECK(net->neuron_count == neurons_antes);
        CHECK(net->synapse_count == synapses_antes);
        CHECK(le->binding_count == bindings_antes);

        /* O callback de limites recusa crescimento sem deixar estado parcial. */
        learning_engine_set_growth_guard(le, negar_crescimento, NULL);
        CHECK(learning_submit_experience(le, "novo token", EXP_FACT,
                                         1.0f, 13) == 1);
        CHECK(learning_apply_pending(le) == 0);
        CHECK(net->neuron_count == neurons_antes);
        CHECK(net->synapse_count == synapses_antes);
        CHECK(le->binding_count == bindings_antes);
        learning_engine_set_growth_guard(le, NULL, NULL);

        /* Thread em 2o plano: envia, espera, para e confere. */
        CHECK(learning_engine_start(le) == 1);
        CHECK(learning_submit_experience(le, "o passaro canta", EXP_FACT,
                                         1.0f, 4) == 1);
        CHECK(learning_submit_experience(le, "a flor cresce", EXP_FACT,
                                         1.0f, 5) == 1);
        dormir_ms(200);
        learning_engine_stop(le);
        CHECK(learning_learned_count(le) == 6);
        CHECK(experience_count(le->pending) == 0);

        /* Salvamento/ aprendizado seguram a barreira; submissão direta não
         * pode entrar depois da drenagem e ficar fora do checkpoint. */
        {
            SubmissionAttempt attempt;
            pthread_t thread;

            memset(&attempt, 0, sizeof attempt);
            attempt.engine = le;
            CHECK(pthread_mutex_init(&attempt.lock, NULL) == 0);
            CHECK(pthread_cond_init(&attempt.ready, NULL) == 0);
            learning_engine_transaction_begin(le);
            CHECK(pthread_create(&thread, NULL, submeter_em_thread,
                                 &attempt) == 0);
            pthread_mutex_lock(&attempt.lock);
            while (!attempt.started) {
                pthread_cond_wait(&attempt.ready, &attempt.lock);
            }
            pthread_mutex_unlock(&attempt.lock);
            dormir_ms(50);
            pthread_mutex_lock(&attempt.lock);
            CHECK(attempt.finished == 0);
            pthread_mutex_unlock(&attempt.lock);
            learning_engine_transaction_end(le);
            CHECK(pthread_join(thread, NULL) == 0);
            CHECK(attempt.finished == 1 && attempt.accepted == 1);
            CHECK(experience_count(le->pending) == 1);
            CHECK(learning_apply_pending(le) == 0);
            CHECK(experience_count(le->pending) == 0);
            pthread_cond_destroy(&attempt.ready);
            pthread_mutex_destroy(&attempt.lock);
        }
        learning_engine_destroy(le);
        destruir_rede(net);
    }

    /* ----- 5. Metabolismo ----- */
    SECAO("metabolismo (estados, gasto e recuperacao)");
    {
        Metabolism *m = metabolism_create(10.0f, 100);

        CHECK(m != NULL);
        CHECK(m->state == MET_REST);
        CHECK(m->energy > 0.99f);
        metabolism_set_state(m, MET_THOUGHT);
        CHECK(m->state == MET_THOUGHT);
        CHECK(strcmp(metabolism_state_name(MET_THOUGHT), "pensamento") == 0);
        CHECK(strcmp(metabolism_state_name(MET_REST), "repouso") == 0);
        CHECK(metabolism_spend(m, 0.3f) == 1);
        CHECK(m->energy > 0.69f && m->energy < 0.71f);
        CHECK(metabolism_spend(m, 0.9f) == 0); /* sem saldo: falha */
        CHECK(m->energy > 0.69f && m->energy < 0.71f);
        metabolism_recover(m, 0.5f);
        CHECK(m->energy > 0.99f); /* limitado a 1.0 */
        metabolism_set_state(m, 99); /* estado invalido: ignorado */
        CHECK(m->state == MET_THOUGHT);
        metabolism_destroy(m);
    }

    /* ----- 6. Profundidade adaptativa ----- */
    SECAO("profundidade adaptativa");
    {
        Metabolism *m = metabolism_create(10.0f, 100);

        CHECK(metabolism_adaptive_depth(m, 0.0f) == 1);
        CHECK(metabolism_adaptive_depth(m, 0.5f) == 4); /* 1 + 3 */
        CHECK(metabolism_adaptive_depth(m, 1.0f) == 8);
        CHECK(metabolism_adaptive_depth(m, 0.9f) == 7); /* 1 + 6 */
        CHECK(m->depth == 7);
        metabolism_destroy(m);
    }

    /* ----- 7. Orcamento de energia ----- */
    SECAO("orcamento de energia");
    {
        EnergyBudget b = energy_budget_create(100.0f);

        CHECK(energy_budget_remaining(&b) > 99.9f);
        CHECK(energy_budget_spend(&b, 30.0f) == 1);
        CHECK(energy_budget_remaining(&b) > 69.9f &&
              energy_budget_remaining(&b) < 70.1f);
        CHECK(energy_budget_spend(&b, 80.0f) == 0); /* acima do resto */
        CHECK(energy_budget_remaining(&b) > 69.9f);
        energy_budget_reset(&b);
        CHECK(energy_budget_remaining(&b) > 99.9f);
    }

    /* ----- 8. Limite de neuronios ativos ----- */
    SECAO("limite de neuronios ativos");
    {
        NeuralNetwork *net = montar_rede(8);
        unsigned int ativos;

        adicionar_neuronio(net, 0.9f, 0.1f);
        adicionar_neuronio(net, 0.9f, 0.5f);
        adicionar_neuronio(net, 0.9f, 0.3f);
        adicionar_neuronio(net, 0.9f, 0.9f);
        adicionar_neuronio(net, 0.9f, 0.2f);
        CHECK(activity_count_active(net) == 5);
        ativos = activity_limit_active(net, 2);
        CHECK(ativos == 2);
        CHECK(activity_count_active(net) == 2);
        /* Ficam os dois mais importantes (0.9 e 0.5). */
        CHECK(net->neurons[1].activation > 0.1f);
        CHECK(net->neurons[3].activation > 0.1f);
        CHECK(net->neurons[0].activation < 0.1f);
        destruir_rede(net);
    }

    /* ----- 9. Intencoes ----- */
    SECAO("intencoes");
    {
        IntentionManager *im = intention_manager_create(2);
        unsigned long id_a;
        unsigned long id_b;
        unsigned long id_c;
        unsigned long id_d;
        Intention *proxima;

        CHECK(im != NULL);
        id_a = intention_add(im, "aprender palavras", 3, 1.0f, 10,
                             "curiosidade");
        id_b = intention_add(im, "revisar memoria", 9, 1.0f, 10,
                             "consolidacao");
        CHECK(id_a != 0);
        CHECK(id_b != 0);
        /* Limite de ativas atingido: terceira e recusada. */
        id_c = intention_add(im, "explorar conceitos", 5, 1.0f, 10,
                             "curiosidade");
        CHECK(id_c == 0);
        CHECK(intention_count_active(im) == 2);
        /* Escolhe a de maior prioridade. */
        proxima = intention_next(im);
        CHECK(proxima != NULL);
        CHECK(proxima->id == id_b);
        CHECK(proxima->priority == 9);
        intention_complete(im, id_b);
        CHECK(intention_count_active(im) == 1);
        proxima = intention_next(im);
        CHECK(proxima != NULL && proxima->id == id_a);
        /* Expira por limite de ciclos. */
        id_d = intention_add(im, "tarefa curta", 1, 1.0f, 1, "teste");
        CHECK(id_d != 0);
        CHECK(intention_count_active(im) == 2);
        intention_tick(im);
        CHECK(intention_count_active(im) == 1); /* id_d expirou */
        intention_cancel(im, id_a);
        CHECK(intention_count_active(im) == 0);
        CHECK(intention_next(im) == NULL);
        intention_manager_destroy(im);
    }

    /* ----- 10. Raciocinio com incerteza ----- */
    SECAO("raciocinio com incerteza");
    {
        char conclusao[512];
        char fatos_longos[1024];
        float confianca = 0.0f;
        int sabe = -1;
        int ok;
        int i;
        const char *hipoteses[] = {"o gato dorme", "o carro voa"};
        const char *partes[8];
        char partes_buf[4][128];
        int n_partes;

        ok = reasoning_solve("onde o cachorro corre no parque?",
                             "o cachorro corre no parque",
                             conclusao, (int)sizeof conclusao,
                             &confianca, &sabe);
        CHECK(ok == 1);
        CHECK(sabe == 1);
        CHECK(confianca >= 0.6f && confianca <= 0.9f);
        CHECK(conclusao[0] != '\0');
        CHECK(contem(conclusao, "cachorro"));

        /* Sem fatos relevantes: admite que nao sabe, sem inventar. */
        confianca = 0.0f;
        sabe = -1;
        conclusao[0] = 'X';
        ok = reasoning_solve("o que e fisica quantica?",
                             "o cachorro corre no parque",
                             conclusao, (int)sizeof conclusao,
                             &confianca, &sabe);
        CHECK(ok == 0);
        CHECK(sabe == 0);
        CHECK(conclusao[0] == '\0');

        /* Um sujeito compartilhado sem o predicado pedido não basta. */
        confianca = 1.0f;
        sabe = 1;
        ok = reasoning_solve("o que o cachorro faz?",
                             "o cachorro é um animal",
                             conclusao, (int)sizeof conclusao,
                             &confianca, &sabe);
        CHECK(ok == 0);
        CHECK(sabe == 0);
        CHECK(confianca == 0.0f);
        CHECK(conclusao[0] == '\0');

        /* Prefixos de palavra não são prova: carro != carroceria. */
        ok = reasoning_solve("o carro avança até a estação",
                             "a carroceria foi reparada",
                             conclusao, (int)sizeof conclusao,
                             &confianca, &sabe);
        CHECK(ok == 0);
        CHECK(sabe == 0);
        CHECK(conclusao[0] == '\0');

        /* Evidencia extensa nao perde fatos apos os primeiros 64 tokens. */
        fatos_longos[0] = '\0';
        for (i = 0; i < 70; i++) {
            size_t usados = strlen(fatos_longos);
            snprintf(fatos_longos + usados, sizeof fatos_longos - usados,
                     "ruido ");
        }
        {
            size_t usados = strlen(fatos_longos);
            snprintf(fatos_longos + usados, sizeof fatos_longos - usados,
                     "cachorro corre no parque");
        }
        ok = reasoning_solve("onde o cachorro corre no parque?", fatos_longos,
                             conclusao, (int)sizeof conclusao,
                             &confianca, &sabe);
        CHECK(ok == 1);
        CHECK(sabe == 1);

        /* Avaliacao de hipoteses: maior sobreposicao com a evidencia. */
        {
            float conf_hip = 0.0f;
            const char *hipoteses_parciais[] = {
                "carro voa", "trem nada"
            };
            int melhor = reasoning_evaluate_hypotheses(
                hipoteses, 2, "o gato dorme no sofa", &conf_hip);
            CHECK(melhor == 0);
            CHECK(conf_hip > 0.0f);

            /* Correspondências apenas por prefixo não selecionam hipótese. */
            melhor = reasoning_evaluate_hypotheses(
                hipoteses_parciais, 2, "a carroceria voada", &conf_hip);
            CHECK(melhor == -1);
            CHECK(conf_hip == 0.0f);

            /* Sem evidência, não escolhe arbitrariamente o primeiro item. */
            melhor = reasoning_evaluate_hypotheses(
                hipoteses, 2, "", &conf_hip);
            CHECK(melhor == -1);
            CHECK(conf_hip == 0.0f);
        }
        /* Divisao de problema. */
        n_partes = reasoning_split_problem("estudar e praticar, revisar",
                                           partes_buf, 4);
        CHECK(n_partes == 3);
        CHECK(strcmp(partes_buf[0], "estudar") == 0);
        CHECK(strcmp(partes_buf[1], "praticar") == 0);
        CHECK(strcmp(partes_buf[2], "revisar") == 0);
        (void)partes;
    }

    /* ----- 11. Pensamento duplo ----- */
    SECAO("pensamento duplo (interno + verbal)");
    {
        InternalThought *it = internal_create();
        VerbalThought *vt = verbal_create();
        char resposta[512];
        int n_notas;

        CHECK(it != NULL);
        CHECK(vt != NULL);
        /* Contradicao: "nao" + algo afirmado no contexto. */
        n_notas = internal_process(it, "o cachorro nao voa",
                                   "o cachorro corre no parque");
        CHECK(n_notas > 0);
        CHECK(it->found_contradiction == 1);
        CHECK(it->missing_knowledge == 0);
        CHECK(internal_note(it, 0) != NULL);
        CHECK(internal_note(it, 99) == NULL);
        /* Conhecimento ausente: contexto vazio. */
        n_notas = internal_process(it, "o que e o ceu?", "");
        CHECK(it->missing_knowledge == 1);
        CHECK(it->found_contradiction == 0);
        CHECK(n_notas > 0);
        /* Verbal: usa o contexto de memoria quando houver. */
        CHECK(verbal_formulate(vt, "o que o cachorro faz?",
                               "o cachorro corre no parque",
                               resposta, sizeof resposta) == 1);
        CHECK(contem(resposta, "corre no parque"));
        CHECK(vt->has_draft == 1);
        /* Verbal: sem contexto, admite que nao sabe o suficiente. */
        CHECK(verbal_formulate(vt, "o que e fisica quantica?", "",
                               resposta, sizeof resposta) == 1);
        CHECK(contem(resposta, "Não sei"));
        CHECK(verbal_formulate(vt, "", "contexto", resposta,
                               sizeof resposta) == 0);
        internal_destroy(it);
        verbal_destroy(vt);
    }

    /* ----- 12. Autocorrecao ----- */
    SECAO("autocorrecao");
    {
        int problemas;
        char corrigida[512];
        int mudou;

        problemas = self_correction_check("", "oi?", 0.9f);
        CHECK((problemas & ISSUE_EMPTY) != 0);
        problemas = self_correction_check("sim", "tudo bem?", 0.9f);
        CHECK((problemas & ISSUE_INCOMPLETE) != 0);
        problemas = self_correction_check("resposta completa aqui agora",
                                          "pergunta?", 0.2f);
        CHECK((problemas & ISSUE_LOW_CONFIDENCE) != 0);
        problemas = self_correction_check("Não sei responder isso.",
                                          "Qual e a capital?", 0.9f);
        CHECK((problemas & ISSUE_NO_EVIDENCE) != 0);
        problemas = self_correction_check(
            "O cachorro correu no parque hoje.", "O que aconteceu?", 0.9f);
        CHECK(problemas == ISSUE_NONE);
        /* Correcao: ressalva de incerteza com confianca baixa. */
        mudou = self_correction_fix("resposta curta", 0.2f, corrigida,
                                    (int)sizeof corrigida);
        CHECK(mudou == 1);
        CHECK(contem(corrigida, "Não tenho certeza"));
        /* Correcao: remove repeticao obvia. */
        mudou = self_correction_fix("o o gato gato correu", 0.9f, corrigida,
                                    (int)sizeof corrigida);
        CHECK(mudou == 1);
        CHECK(strcmp(corrigida, "o gato correu") == 0);
        /* Resposta boa com confianca alta: nada a corrigir. */
        mudou = self_correction_fix("O cachorro correu no parque.", 0.9f,
                                    corrigida, (int)sizeof corrigida);
        CHECK(mudou == 0);
        CHECK(strcmp(corrigida, "O cachorro correu no parque.") == 0);
    }

    /* ----- 13. Planejamento ----- */
    SECAO("planejamento");
    {
        Plan p = planning_create_plan("aprender C",
                                      "ler livro; praticar; revisar");
        const char *passo;

        CHECK(p.step_count == 3);
        CHECK(planning_done(&p) == 0);
        passo = planning_next_step(&p);
        CHECK(passo != NULL && strcmp(passo, "ler livro") == 0);
        passo = planning_next_step(&p);
        CHECK(passo != NULL && strcmp(passo, "praticar") == 0);
        passo = planning_next_step(&p);
        CHECK(passo != NULL && strcmp(passo, "revisar") == 0);
        CHECK(planning_next_step(&p) == NULL);
        CHECK(planning_done(&p) == 1);
    }

    /* ----- 14. Associacao ----- */
    SECAO("associacao entre conceitos");
    {
        SemanticNet sn;
        AssociativeMemory am;
        Concept conceitos[8];
        Relation relacoes[8];
        Association assocs[8];
        char saida[8][64];
        int encontrados;

        memset(&sn, 0, sizeof sn);
        memset(&am, 0, sizeof am);
        sn.concepts = conceitos;
        sn.concept_capacity = 8;
        sn.relations = relacoes;
        sn.relation_capacity = 8;
        sn.next_id = 1;
        am.items = assocs;
        am.capacity = 8;
        /* Conceitos: 1=cachorro, 2=animal, 3=parque. */
        conceitos[0].id = 1;
        snprintf(conceitos[0].name, 64, "cachorro");
        conceitos[1].id = 2;
        snprintf(conceitos[1].name, 64, "animal");
        conceitos[2].id = 3;
        snprintf(conceitos[2].name, 64, "parque");
        sn.concept_count = 3;
        sn.next_id = 4;
        relacoes[0].from_id = 1;
        relacoes[0].to_id = 2;
        relacoes[0].type = REL_IS_A;
        relacoes[0].strength = 0.8f;
        relacoes[1].from_id = 1;
        relacoes[1].to_id = 3;
        relacoes[1].type = REL_RELATED;
        relacoes[1].strength = 0.6f;
        sn.relation_count = 2;
        /* Memoria associativa: cachorro <-> animal (duplicado de proposito,
         * para testar a deduplicacao). */
        assocs[0].a = 1;
        assocs[0].b = 2;
        assocs[0].strength = 0.7f;
        am.count = 1;

        encontrados = association_find(&sn, &am, "cachorro", saida, 8);
        CHECK(encontrados == 2);
        /* Reforca/cria associacao com conceito novo. */
        association_strengthen(&sn, &am, "gato", "animal", 0.5f);
        encontrados = association_find(&sn, &am, "gato", saida, 8);
        CHECK(encontrados == 1);
        CHECK(strcmp(saida[0], "animal") == 0);
        CHECK(sn.concept_count == 4);
    }

    /* ----- 15. Log de experiencias ----- */
    SECAO("log de experiencias");
    {
        ExperienceLog *log = experience_log_create();

        CHECK(log != NULL);
        CHECK(experience_add(log, "fato um", EXP_FACT, 1.0f, 1) == 1);
        CHECK(experience_add(log, "feedback bom", EXP_FEEDBACK, 0.8f, 2) == 1);
        CHECK(experience_add(log, "hipotese", EXP_HYPOTHESIS, 0.0f, 3) == 1);
        CHECK(experience_add(log, "recompensa inválida", EXP_FEEDBACK,
                             NAN, 4) == 0);
        CHECK(experience_count(log) == 3);
        CHECK(experience_feedback_count(log) == 1);
        experience_log_destroy(log);
    }

    printf("\n==============================\n");
    printf("RESULTADO: %d/%d testes passaram\n", testes_ok, total_testes);
    printf("==============================\n");
    return 0;
}
