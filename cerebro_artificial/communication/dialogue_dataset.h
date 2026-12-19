/* dialogue_dataset.h - Exemplos de diálogo separados da memória factual. */
#ifndef CEREBRO_DIALOGUE_DATASET_H
#define CEREBRO_DIALOGUE_DATASET_H

struct Brain;
typedef struct DialogueDataset DialogueDataset;

DialogueDataset *dialogue_dataset_create(void);
void dialogue_dataset_destroy(DialogueDataset *dataset);
/* Carrega TSV: intent<TAB>fala-do-usuário<TAB>resposta-do-Brain.
 * Retorna um novo conjunto completo; em erro, retorna NULL sem dados parciais. */
DialogueDataset *dialogue_dataset_load_file(const char *path,
                                           unsigned int *loaded_entries);
/* Troca o dataset do Brain de forma sincronizada. Não aprende fatos,
 * episódios nem relações semânticas. */
int brain_dialogue_dataset_load_file(struct Brain *brain, const char *path,
                                     unsigned int *loaded_entries);
/* Seleciona uma resposta em rodízio dentro do intent. O chamador deve manter
 * brain->lock enquanto usa este método, para proteger o cursor do dataset. */
int dialogue_dataset_pick(DialogueDataset *dataset, const char *intent,
                          char *out, unsigned int out_size);
unsigned int dialogue_dataset_count(const DialogueDataset *dataset);

#endif
