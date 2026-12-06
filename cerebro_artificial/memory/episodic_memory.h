/* episodic_memory.h - Memoria episodica (Etapa 3). Experiencias e eventos. */
#ifndef CEREBRO_EPISODIC_MEMORY_H
#define CEREBRO_EPISODIC_MEMORY_H

typedef struct {
    unsigned long id;
    char text[256];
    unsigned long tick;
    float importance;
} Episode;

typedef struct {
    Episode *episodes;
    unsigned int count;
    unsigned int capacity;
    unsigned long next_id;
} EpisodicMemory;

EpisodicMemory *episodic_create(void);
void episodic_destroy(EpisodicMemory *em);
/* Registra um episodio. Devolve o id. */
unsigned long episodic_add(EpisodicMemory *em, const char *text,
                           unsigned long tick, float importance);
/* Recupera os episodios mais recentes (ate max_out). Devolve a quantidade. */
int episodic_recall_recent(const EpisodicMemory *em, char out[][256], int max_out);
/* Busca episodios que contenham o termo. Devolve a quantidade. */
int episodic_search(const EpisodicMemory *em, const char *term,
                    char out[][256], int max_out);
unsigned int episodic_count(const EpisodicMemory *em);
#endif
