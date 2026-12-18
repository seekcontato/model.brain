/* continuous_learning.h - Aprendizado continuo em 2o plano (Etapa 6).
 * A fila e sincronizada separadamente do mutex compartilhado do modelo,
 * usado para coordenar aprendizado, inferencia, ticks e checkpoints. */
#ifndef CEREBRO_CONTINUOUS_LEARNING_H
#define CEREBRO_CONTINUOUS_LEARNING_H

#include <pthread.h>
#include "core/neural_network.h"
#include "learning/experience.h"
#include "learning/plasticity.h"

#define LEARNING_TOKEN_MAX_BYTES 127u
#define LEARNING_CONTENT_MAX_TOKENS 128u

/* Mapeamento explícito: token lexical canônico -> neurônio único. */
typedef struct {
    char token[LEARNING_TOKEN_MAX_BYTES + 1u];
    unsigned long neuron_id;
} TokenBinding;

/* Chamado sob o lock do modelo antes de qualquer crescimento semântico. */
typedef int (*LearningGrowthGuard)(void *context,
                                   unsigned int new_neurons,
                                   unsigned int new_synapses,
                                   unsigned int new_bindings);

typedef struct {
    NeuralNetwork *net;             /* rede treinada */
    TokenBinding *bindings;         /* tokens ligados explicitamente a neurônios */
    unsigned int binding_count;
    unsigned int binding_capacity;
    ExperienceLog *pending;         /* experiencias aguardando processamento */
    pthread_t thread;
    pthread_mutex_t lock;           /* fila, estado e contador */
    pthread_mutex_t lifecycle_lock; /* serializa start/stop */
    pthread_mutex_t submission_lock; /* serializa submissões com save/learn */
    pthread_mutex_t *model_lock;    /* emprestado; pode ser NULL */
    int running;
    int thread_started;
    unsigned long learned_count;
    unsigned long rejected_count;
    unsigned long generation;       /* invalida lotes destacados antes de load */
    LearningGrowthGuard growth_guard;
    void *growth_guard_context;
} LearningEngine;

/* Variante com mutex externo para proteger a rede em uso pelo cerebro. */
LearningEngine *learning_engine_create_with_lock(NeuralNetwork *net,
                                                  pthread_mutex_t *model_lock);
/* Compatibilidade para usos/testes que nao compartilham a rede. */
LearningEngine *learning_engine_create(NeuralNetwork *net);
void learning_engine_destroy(LearningEngine *le);
/* Inicia a thread de aprendizado em segundo plano. */
int learning_engine_start(LearningEngine *le);
/* Para a thread e aplica o que ficou pendente. */
void learning_engine_stop(LearningEngine *le);
/* Transação exclui novas submissões durante aprendizado/save coordenado. */
void learning_engine_transaction_begin(LearningEngine *le);
void learning_engine_transaction_end(LearningEngine *le);
/* Variantes que exigem a transação já adquirida pelo chamador. */
int learning_engine_start_in_transaction(LearningEngine *le);
void learning_engine_stop_in_transaction(LearningEngine *le);
/* Envia uma experiencia para aprender em segundo plano. */
int learning_submit_experience(LearningEngine *le, const char *text, int kind,
                               float reward, unsigned long tick);
/* Submete sem reacquirir a transação; exige begin/end pelo chamador. */
int learning_submit_experience_in_transaction(LearningEngine *le,
                                              const char *text, int kind,
                                              float reward,
                                              unsigned long tick);
/* Quantas experiencias ja foram aprendidas. */
unsigned long learning_learned_count(LearningEngine *le);
/* Consulta sincronizada do estado da thread. */
int learning_engine_is_running(LearningEngine *le);
/* Aplica imediatamente as experiencias pendentes (modo sincrono, p/ testes). */
unsigned int learning_apply_pending(LearningEngine *le);
/* Valida a correspondência persistida sem normalizar nem truncar tokens. */
int learning_bindings_validate(const NeuralNetwork *net,
                               const TokenBinding *bindings,
                               unsigned int binding_count);
/* Troca rede e mapeamentos atomicamente; caller protege o modelo com lock. */
int learning_engine_replace_content_state(LearningEngine *le,
                                          NeuralNetwork *net,
                                          TokenBinding *bindings,
                                          unsigned int binding_count);
/* Define a verificação de limites globais chamada antes de crescer. */
void learning_engine_set_growth_guard(LearningEngine *le,
                                      LearningGrowthGuard guard,
                                      void *context);
#endif
