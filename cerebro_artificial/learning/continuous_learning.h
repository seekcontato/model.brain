/* continuous_learning.h - Aprendizado continuo em 2o plano (Etapa 6).
 * A conversa usa um snapshot consistente dos parametros enquanto o
 * treinamento atualiza uma copia em segundo plano. */
#ifndef CEREBRO_CONTINUOUS_LEARNING_H
#define CEREBRO_CONTINUOUS_LEARNING_H

#include <pthread.h>
#include "core/neural_network.h"
#include "learning/experience.h"

typedef struct {
    NeuralNetwork *net;        /* rede treinada (copia de trabalho) */
    ExperienceLog *pending;    /* experiencias aguardando processamento */
    pthread_t thread;
    pthread_mutex_t lock;
    int running;
    unsigned long learned_count;
} LearningEngine;

LearningEngine *learning_engine_create(NeuralNetwork *net);
void learning_engine_destroy(LearningEngine *le);
/* Inicia a thread de aprendizado em segundo plano. */
int learning_engine_start(LearningEngine *le);
/* Para a thread e aplica o que ficou pendente. */
void learning_engine_stop(LearningEngine *le);
/* Envia uma experiencia para aprender em segundo plano. */
int learning_submit_experience(LearningEngine *le, const char *text, int kind,
                               float reward, unsigned long tick);
/* Quantas experiencias ja foram aprendidas. */
unsigned long learning_learned_count(LearningEngine *le);
/* Aplica imediatamente as experiencias pendentes (modo sincrono, p/ testes). */
unsigned int learning_apply_pending(LearningEngine *le);
#endif
