/* knowledge_gap.h - Lacunas de conhecimento (curiosidade funcional).
 * Quando o cerebro nao sabe responder uma pergunta, a pergunta vira
 * uma lacuna: fica registrada com as palavras-chave do que falta
 * aprender, um contador de quantas vezes foi perguntada e uma
 * intencao de aprendizado no IntentionManager (origem "curiosidade").
 * Lacunas genéricas usam comparação lexical exata no mesmo fato; lacunas com
 * tipo esperado exigem fatos contextual/candidato correlacionados na mesma
 * frase e tipo explícito compatível. A polaridade precisa ser filtrada pelo
 * chamador. As lacunas sao estado da sessao: nao vao
 * para o checkpoint (o checkpoint nao persiste intencoes).
 * Em pt-BR. */
#ifndef CEREBRO_KNOWLEDGE_GAP_H
#define CEREBRO_KNOWLEDGE_GAP_H

#include "cognition/intention.h"
#include "memory/semantic_memory.h"

#define GAPS_MAX_PALAVRAS_CHAVE 8
#define GAPS_MAX_TOTAL 128

typedef struct {
    char question[128];
    char keywords[GAPS_MAX_PALAVRAS_CHAVE][64];
    unsigned int keyword_count;
    unsigned int times_asked;
    int resolved; /* 0 = aberta, 1 = resolvida */
    unsigned long intention_id; /* 0 se nao coube intencao no gerenciador */
    SemanticEntityType expected_type; /* Unknown para templates genéricos */
    SemanticEntityType expected_context_type; /* tipo do país/entidade consultada */
} KnowledgeGap;

typedef struct {
    KnowledgeGap *items;
    unsigned int count;
    unsigned int capacity;
} KnowledgeGaps;

KnowledgeGaps *gaps_create(void);
void gaps_destroy(KnowledgeGaps *g);

/* 1 se o texto parece uma pergunta (tem "?" ou comeca com palavra
 * interrogativa: qual, que, como, onde, quando, quem, ...). */
int gaps_looks_like_question(const char *text);

/* Registra a pergunta como lacuna (ou incrementa times_asked se a
 * mesma pergunta ja existe aberta). Cria uma intencao de aprendizado
 * no gerenciador (se houver espaco). Devolve 1 se registrou. */
int gaps_register(KnowledgeGaps *g, const char *question,
                  IntentionManager *im);

/* Verifica se um fato recem-aprendido resolve alguma lacuna aberta:
 * todas as palavras-chave precisam aparecer no sujeito e/ou objeto do
 * mesmo fato, na ordem da pergunta. O chamador deve filtrar negacoes.
 * Devolve quantas resolveu. */
int gaps_check_fact(KnowledgeGaps *g, const char *subject,
                    const char *relation, const char *object,
                    IntentionManager *im);

/* Resolve somente quando os fatos contextual e candidato formam o mesmo
 * padrão relacional e os tipos explícitos de contexto e candidato coincidem. */
int gaps_check_typed_fact_pair(KnowledgeGaps *g,
                               const char *context_subject,
                               const char *context_relation,
                               const char *context_object,
                               SemanticEntityType context_type,
                               const char *answer_subject,
                               const char *answer_relation,
                               SemanticEntityType answer_type,
                               IntentionManager *im);

unsigned int gaps_count(const KnowledgeGaps *g);
unsigned int gaps_count_open(const KnowledgeGaps *g);
unsigned int gaps_count_resolved(const KnowledgeGaps *g);
/* Lacuna por indice (NULL se fora do intervalo). */
const KnowledgeGap *gaps_get(const KnowledgeGaps *g, unsigned int i);

#endif
