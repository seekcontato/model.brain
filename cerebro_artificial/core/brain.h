/* brain.h - O cerebro artificial integrado (Etapa 10).
 * Agrega todas as redes e subsistemas e coordena o ciclo de vida.
 * Este header inclui todos os subsistemas; nenhum subsistema inclui brain.h. */
#ifndef CEREBRO_BRAIN_H
#define CEREBRO_BRAIN_H

#include <pthread.h>
#include "core/neural_network.h"
#include "core/neural_region.h"
#include "core/scheduler.h"
#include "language/breg_alphabet.h"
#include "language/character_network.h"
#include "language/lexical_network.h"
#include "language/semantic_network.h"
#include "language/word_generator.h"
#include "language/autoregressive.h"
#include "memory/distributed_memory.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "memory/associative_memory.h"
#include "cognition/verbal_thought.h"
#include "cognition/internal_thought.h"
#include "cognition/reasoning.h"
#include "cognition/intention.h"
#include "learning/experience.h"
#include "learning/continuous_learning.h"
#include "learning/knowledge_gap.h"
#include "metabolism/cognitive_metabolism.h"
#include "security/permissions.h"
#include "security/limits.h"

typedef struct DialogueDataset DialogueDataset;

typedef struct Brain {
    char name[64];
    /* Nucleo neural: regioes com redes especializadas. */
    NeuralRegion *cognitive;   /* raciocinio, planejamento, intencao */
    NeuralRegion *linguistic;  /* caracteres, lexical, semantica */
    NeuralRegion *memory_region; /* memoria */
    NeuralRegion *adaptive;    /* aprendizado, plasticidade */
    Scheduler *scheduler;
    /* Linguagem. */
    CharNetwork *chars;
    Lexicon *lexicon;
    SemanticNet *semnet;
    WordGenerator *wordgen;
    AutoReg *autoreg;
    DialogueDataset *dialogue_dataset; /* exemplos, sem fatos semânticos */
    /* Memoria. */
    DistributedMemory *distmem;
    EpisodicMemory *episodic;
    SemanticMemory *semmem;
    AssociativeMemory *assoc;
    /* Cognicao. */
    VerbalThought *verbal;
    InternalThought *internal;
    IntentionManager *intentions;
    KnowledgeGaps *gaps; /* lacunas de conhecimento (curiosidade) */
    CognitiveState cognitive_state;
    /* Aprendizado e metabolismo. */
    LearningEngine *learning;
    Metabolism *metabolism;
    ExperienceLog *experiences;
    /* Seguranca. */
    Permissions permissions;
    Limits limits;
    /* Estado global. */
    unsigned long tick;
    unsigned long next_neuron_id;
    pthread_mutex_t lock; /* protege estado/modelo contra worker e checkpoints */
} Brain;

Brain *brain_create(const char *name);
void brain_destroy(Brain *brain);
/* Um ciclo do cerebro: envelhece neuronios, propaga as regioes,
 * consolida quando for a hora. */
void brain_tick(Brain *brain);
/* Aprende um texto: treina caracteres, lexico, semantica, autorregressao
 * e registra a experiencia. is_fact=1 indica fato confirmado. */
void brain_learn_text(Brain *brain, const char *text, int is_fact);
/* Extrai um fato "X é Y" de uma frase simples (objeto = frase
 * completa depois do conector). Devolve 1 se achou; devolve 0 quando
 * há marcador lexical conhecido de negação, pois o esquema não guarda
 * polaridade. Usado pelo reparo de checkpoints antigos. */
int brain_extrair_fato(const char *texto, char *sujeito,
                       size_t sujeito_tam, char *objeto, size_t objeto_tam);
/* Responde a uma entrada (ciclo completo de dialogo). Devolve 1 se
 * respondeu, 0 se nao soube. */
int brain_respond(Brain *brain, const char *input, char *out, size_t out_size);
/* Salva/carrega o cerebro inteiro (checkpoints). Devolve 1 se ok. */
int brain_save(Brain *brain, const char *dir);
int brain_load(Brain *brain, const char *dir);
/* Aplica a regra de Hebb na rede de aprendizado da regiao adaptativa:
 * neuronios que dispararam juntos fortalecem a conexao. E o reforco
 * sinaptico do treino, sobre a MESMA rede que o chat usa. */
void brain_plasticidade(Brain *brain, float taxa);
/* Armazena um padrao distribuido simples para um texto na memoria
 * distribuida, usando neuronios da rede de memoria. */
void brain_distmem_store_text(Brain *brain, const char *text,
                              float importance);
/* Imprime um resumo do estado (neurônios, sinapses, palavras, memorias). */
void brain_stats(const Brain *brain);
#endif
