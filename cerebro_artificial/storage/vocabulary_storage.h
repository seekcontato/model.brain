/* vocabulary_storage.h - Persistencia do vocabulario (Etapa 10).
 * Formato texto legivel (uma palavra por linha, com usos e forca). */
#ifndef CEREBRO_VOCABULARY_STORAGE_H
#define CEREBRO_VOCABULARY_STORAGE_H

#include "language/lexical_network.h"

/* Salva o lexico em arquivo texto. Devolve 1 se ok. */
int vocabulary_storage_save(const Lexicon *lex, const char *path);
/* Carrega o lexico de um arquivo texto. Devolve o lexico ou NULL. */
Lexicon *vocabulary_storage_load(const char *path);
#endif
