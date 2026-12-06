/* lexical_network.h - Rede lexical (Etapa 2).
 * Cada palavra tem identidade propria (ID lexical, diferente dos IDs
 * de caracteres). */
#ifndef CEREBRO_LEXICAL_NETWORK_H
#define CEREBRO_LEXICAL_NETWORK_H

typedef struct {
    unsigned long id;
    char word[128];
    unsigned long uses;
    float strength; /* 0.0 a 1.0 */
} WordEntry;

typedef struct {
    WordEntry *entries;
    unsigned int count;
    unsigned int capacity;
    unsigned long next_id;
} Lexicon;

Lexicon *lexicon_create(void);
void lexicon_destroy(Lexicon *lex);
/* Adiciona uma palavra (ou reforca se ja existe). Devolve o ID lexical. */
unsigned long lexicon_add_word(Lexicon *lex, const char *word);
/* Busca uma palavra; NULL se nao existir. */
WordEntry *lexicon_find(Lexicon *lex, const char *word);
/* Busca por ID lexical; NULL se nao existir. */
WordEntry *lexicon_find_by_id(Lexicon *lex, unsigned long id);
/* Aprende todas as palavras de um texto (separa por espaco/pontuacao). */
void lexicon_learn_text(Lexicon *lex, const char *text);
/* 1 se a palavra existe no vocabulario. */
int lexicon_contains(Lexicon *lex, const char *word);
unsigned int lexicon_count(const Lexicon *lex);
/* Enfraquece palavras pouco usadas (esquecimento lexical). */
void lexicon_decay(Lexicon *lex, float amount);
#endif
