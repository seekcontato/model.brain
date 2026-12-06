/* continuous_learning.c - Aprendizado continuo em 2o plano (Etapa 6).
 * A conversa usa um snapshot consistente dos parametros enquanto o
 * treinamento atualiza uma copia em segundo plano. */
#define _POSIX_C_SOURCE 200809L

#include "learning/continuous_learning.h"

#include <stdlib.h>
#include <time.h>
#include "learning/plasticity.h"

/* Intervalo de espera da thread quando a fila esta vazia: 10 ms. */
#define LEARNING_ESPERA_VAZIA_NS 10000000L
/* Pausa curta apos processar um lote, para nao monopolizar a CPU. */
#define LEARNING_ESPERA_LOTE_NS 1000000L

LearningEngine *learning_engine_create(NeuralNetwork *net)
{
    LearningEngine *le;

    if (net == NULL) {
        return NULL;
    }
    le = calloc(1, sizeof *le);
    if (le == NULL) {
        return NULL;
    }
    le->net = net;
    le->pending = experience_log_create();
    if (le->pending == NULL) {
        free(le);
        return NULL;
    }
    if (pthread_mutex_init(&le->lock, NULL) != 0) {
        experience_log_destroy(le->pending);
        free(le);
        return NULL;
    }
    le->running = 0;
    le->learned_count = 0;
    return le;
}

void learning_engine_destroy(LearningEngine *le)
{
    if (le == NULL) {
        return;
    }
    if (le->running) {
        learning_engine_stop(le);
    }
    experience_log_destroy(le->pending);
    pthread_mutex_destroy(&le->lock);
    free(le);
}

/* Processa as experiencias pendentes. Pressupoe o mutex ja travado.
 * Devolve quantas foram processadas. */
static unsigned int aplicar_pendentes_travado(LearningEngine *le)
{
    unsigned int i;
    unsigned int processadas = 0;

    if (le == NULL || le->pending == NULL || le->net == NULL) {
        return 0;
    }
    for (i = 0; i < le->pending->count; i++) {
        const Experience *exp = &le->pending->items[i];
        float taxa;
        /* Fatos com recompensa positiva fortalecem; recompensa negativa
         * enfraquece; sem recompensa, usa uma taxa padrao pequena. */
        if (exp->reward != 0.0f) {
            taxa = 0.05f * exp->reward;
        } else {
            taxa = 0.05f;
        }
        plasticity_apply(le->net, taxa);
        processadas++;
    }
    le->pending->count = 0;
    le->learned_count += processadas;
    return processadas;
}

/* Loop da thread de aprendizado: processa a fila e dorme 10 ms vazia. */
static void *learning_thread_fn(void *arg)
{
    LearningEngine *le = (LearningEngine *)arg;
    struct timespec espera_vazia = {0, LEARNING_ESPERA_VAZIA_NS};
    struct timespec espera_lote = {0, LEARNING_ESPERA_LOTE_NS};

    for (;;) {
        unsigned int pendentes = 0;
        int rodando = 0;

        pthread_mutex_lock(&le->lock);
        rodando = le->running;
        if (le->pending != NULL) {
            pendentes = le->pending->count;
        }
        if (pendentes > 0) {
            aplicar_pendentes_travado(le);
        }
        pthread_mutex_unlock(&le->lock);
        if (!rodando) {
            break;
        }
        if (pendentes == 0) {
            nanosleep(&espera_vazia, NULL);
        } else {
            nanosleep(&espera_lote, NULL);
        }
    }
    return NULL;
}

/* Inicia a thread de aprendizado em segundo plano. */
int learning_engine_start(LearningEngine *le)
{
    if (le == NULL || le->running) {
        return 0;
    }
    le->running = 1;
    if (pthread_create(&le->thread, NULL, learning_thread_fn, le) != 0) {
        le->running = 0;
        return 0;
    }
    return 1;
}

/* Para a thread e aplica o que ficou pendente. */
void learning_engine_stop(LearningEngine *le)
{
    if (le == NULL || !le->running) {
        return;
    }
    pthread_mutex_lock(&le->lock);
    le->running = 0;
    pthread_mutex_unlock(&le->lock);
    pthread_join(le->thread, NULL);
    /* Aplica o que restou na fila antes de encerrar. */
    learning_apply_pending(le);
}

/* Envia uma experiencia para aprender em segundo plano. */
int learning_submit_experience(LearningEngine *le, const char *text, int kind,
                               float reward, unsigned long tick)
{
    int ok;

    if (le == NULL || le->pending == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    ok = experience_add(le->pending, text, kind, reward, tick);
    pthread_mutex_unlock(&le->lock);
    return ok;
}

/* Quantas experiencias ja foram aprendidas. */
unsigned long learning_learned_count(LearningEngine *le)
{
    unsigned long total;

    if (le == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    total = le->learned_count;
    pthread_mutex_unlock(&le->lock);
    return total;
}

/* Aplica imediatamente as experiencias pendentes (modo sincrono, p/ testes). */
unsigned int learning_apply_pending(LearningEngine *le)
{
    unsigned int processadas;

    if (le == NULL) {
        return 0;
    }
    pthread_mutex_lock(&le->lock);
    processadas = aplicar_pendentes_travado(le);
    pthread_mutex_unlock(&le->lock);
    return processadas;
}
