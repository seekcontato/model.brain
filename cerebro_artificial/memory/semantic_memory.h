/* semantic_memory.h - Memoria semantica (Etapa 3). Fatos e conceitos. */
#ifndef CEREBRO_SEMANTIC_MEMORY_H
#define CEREBRO_SEMANTIC_MEMORY_H

typedef enum {
    SEMANTIC_ENTITY_UNKNOWN = 0,
    SEMANTIC_ENTITY_CITY = 1,
    SEMANTIC_ENTITY_COUNTRY = 2
} SemanticEntityType;

/* Alias explícito e direcional; não é transitivo nem promove o tipo do sujeito. */
#define SEMANTIC_RELATION_COUNTRY_ALIAS "sigla de"

typedef struct {
    char subject[64];
    char relation[32];
    char object[64];
    float confidence; /* 0.0 a 1.0 */
    SemanticEntityType subject_type; /* Unknown por padrao */
} Fact;

typedef struct {
    Fact *facts;
    unsigned int count;
    unsigned int capacity;
} SemanticMemory;

SemanticMemory *semmem_create(void);
void semmem_destroy(SemanticMemory *sm);
/* Adiciona um fato (ou reforca a confianca se ja existe). Campos nao podem
 * conter '|', CR ou LF, reservados pela persistencia. Devolve 1 se ok. */
int semmem_add_fact(SemanticMemory *sm, const char *subject,
                    const char *relation, const char *object, float confidence);
/* Adiciona uma declaração explícita de tipo (atualmente City/Country);
 * Unknown nunca substitui um tipo explícito já armazenado. O tipo deve
 * corresponder à relação/objeto da declaração positiva. Usa as mesmas
 * restrições de campos delimitados da API legada. */
int semmem_add_fact_typed(SemanticMemory *sm, const char *subject,
                          const char *relation, const char *object,
                          float confidence, SemanticEntityType subject_type);
/* Tipo explícito da entidade (Unknown sem fonte tipada unívoca com confiança
 * positiva; confiança zero preserva o metadado, mas desativa sua evidência). */
SemanticEntityType semmem_entity_type(const SemanticMemory *sm,
                                      const char *entity);
/* Consulta: o que se sabe sobre subject+relation? Escreve em out.
 * Fatos com confianca zero permanecem guardados, mas nao contam como
 * evidencia. Devolve 1 se encontrou evidencia, 0 se nao sabe. */
int semmem_query(const SemanticMemory *sm, const char *subject,
                 const char *relation, char *out, int out_size);
/* Confianca de um fato exato (-1.0 se o fato nao existe). */
float semmem_fact_confidence(const SemanticMemory *sm, const char *subject,
                             const char *relation, const char *object);
/* Ajusta a confianca de um fato existente somando delta e mantendo-a em 0–1.
 * Devolve 1 se o fato existe e foi reforcado, 0 se nao existe. */
int semmem_reinforce_fact(SemanticMemory *sm, const char *subject,
                          const char *relation, const char *object,
                          float delta);
/* 1 apenas para relações com regra de transitividade implementada e
 * segura (atualmente "é"/"são" e "faz parte de"). */
int semmem_relation_is_transitive(const char *relation);
/* Verifica se um fato decorre da memória. Fatos com confianca zero nao
 * contam como evidencia. Relações transitivas explícitas podem ser
 * encadeadas até 8 passos; as demais só aceitam fato direto.
 * Retorna confiança combinada e profundidade quando esses ponteiros
 * não são NULL. */
int semmem_entails(const SemanticMemory *sm, const char *subject,
                   const char *relation, const char *object,
                   float *confidence, unsigned int *depth);
unsigned int semmem_count(const SemanticMemory *sm);
#endif
