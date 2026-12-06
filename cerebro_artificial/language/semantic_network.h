/* semantic_network.h - Rede semantica (Etapa 2).
 * Aprende conceitos e relacoes entre palavras. */
#ifndef CEREBRO_SEMANTIC_NETWORK_H
#define CEREBRO_SEMANTIC_NETWORK_H

#define REL_IS_A     1
#define REL_RELATED  2
#define REL_PART_OF  3
#define REL_OPPOSITE 4

typedef struct {
    unsigned long id;
    char name[64];
} Concept;

typedef struct {
    unsigned long from_id;
    unsigned long to_id;
    int type;
    float strength; /* 0.0 a 1.0 */
} Relation;

typedef struct {
    Concept *concepts;
    Relation *relations;
    unsigned int concept_count;
    unsigned int relation_count;
    unsigned int concept_capacity;
    unsigned int relation_capacity;
    unsigned long next_id;
} SemanticNet;

SemanticNet *semnet_create(void);
void semnet_destroy(SemanticNet *sn);
/* Adiciona um conceito (ou devolve o existente). Devolve o id. */
unsigned long semnet_add_concept(SemanticNet *sn, const char *name);
/* Adiciona uma relacao entre dois conceitos. Devolve 1 se ok. */
int semnet_add_relation(SemanticNet *sn, const char *from, const char *to,
                        int type, float strength);
/* Busca um conceito pelo nome; NULL se nao existir. */
Concept *semnet_find_concept(SemanticNet *sn, const char *name);
/* Lista os conceitos relacionados a name (ate max_out). Devolve a quantidade. */
int semnet_related(SemanticNet *sn, const char *name, char out[][64], int max_out);
/* Aprende de uma frase simples do tipo "X e Y" (ex.: "cachorro e animal"). */
void semnet_learn_sentence(SemanticNet *sn, const char *sentence);
unsigned int semnet_concept_count(const SemanticNet *sn);
unsigned int semnet_relation_count(const SemanticNet *sn);
#endif
