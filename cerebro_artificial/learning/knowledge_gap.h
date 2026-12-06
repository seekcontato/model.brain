/* knowledge_gap.h - Lacunas de conhecimento (curiosidade funcional).
 * Quando o cerebro nao sabe responder uma pergunta, a pergunta vira
 * uma lacuna: fica registrada com as palavras-chave do que falta
 * aprender, um contador de quantas vezes foi perguntada e uma
 * intencao de aprendizado no IntentionManager (origem "curiosidade").
 * Quando um fato aprendido depois bate com as palavras-chave da
 * lacuna (sujeito ou objeto), a lacuna e marcada como resolvida e a
 * intencao e concluida. As lacunas sao estado da sessao: nao vao
 * para o checkpoint (o checkpoint nao persiste intencoes).
 * Em pt-BR. */
#ifndef CEREBRO_KNOWLEDGE_GAP_H
#define CEREBRO_KNOWLEDGE_GAP_H

#include "cognition/intention.h"

#define GAPS_MAX_PALAVRAS_CHAVE 8
#define GAPS_MAX_TOTAL 128

typedef struct {
    char question[128];
    char keywords[GAPS_MAX_PALAVRAS_CHAVE][64];
    unsigned int keyword_count;
    unsigned int times_asked;
    int resolved; /* 0 = aberta, 1 = resolvida */
    unsigned long intention_id; /* 0 se nao coube intencao no gerenciador */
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
 * resolve quando o sujeito ou o objeto do fato e uma das
 * palavras-chave da pergunta. Marca a lacuna como resolvida e
 * conclui a intencao correspondente. Devolve quantas resolveu. */
int gaps_check_fact(KnowledgeGaps *g, const char *subject,
                    const char *relation, const char *object,
                    IntentionManager *im);

unsigned int gaps_count(const KnowledgeGaps *g);
unsigned int gaps_count_open(const KnowledgeGaps *g);
unsigned int gaps_count_resolved(const KnowledgeGaps *g);
/* Lacuna por indice (NULL se fora do intervalo). */
const KnowledgeGap *gaps_get(const KnowledgeGaps *g, unsigned int i);

#endif
