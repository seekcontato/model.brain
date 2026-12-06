/* association.c - Associacao entre conceitos (Etapa 4).
 * Liga o pensamento interno a memoria associativa e semantica.
 *
 * Nota: este arquivo acessa diretamente os campos publicos de
 * SemanticNet e AssociativeMemory (definidos nos headers), sem
 * depender das implementacoes de language/ e memory/ ainda nao
 * presentes neste diretorio. */
#include "cognition/association.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Busca um conceito pelo nome; NULL se nao existir. */
static Concept *buscar_conceito(SemanticNet *sn, const char *name)
{
    unsigned int i;

    if (sn == NULL || sn->concepts == NULL || name == NULL) {
        return NULL;
    }
    for (i = 0; i < sn->concept_count; i++) {
        if (strcmp(sn->concepts[i].name, name) == 0) {
            return &sn->concepts[i];
        }
    }
    return NULL;
}

/* Busca um conceito pelo id; NULL se nao existir. */
static Concept *buscar_conceito_por_id(SemanticNet *sn, unsigned long id)
{
    unsigned int i;

    if (sn == NULL || sn->concepts == NULL) {
        return NULL;
    }
    for (i = 0; i < sn->concept_count; i++) {
        if (sn->concepts[i].id == id) {
            return &sn->concepts[i];
        }
    }
    return NULL;
}

/* Cria o conceito se nao existir. Devolve o id ou 0 se nao foi possivel. */
static unsigned long obter_ou_criar_conceito(SemanticNet *sn,
                                             const char *name)
{
    Concept *existente = buscar_conceito(sn, name);
    Concept *novo;

    if (existente != NULL) {
        return existente->id;
    }
    if (sn == NULL || name == NULL) {
        return 0;
    }
    if (sn->concept_count >= sn->concept_capacity) {
        unsigned int nova_capacidade =
            sn->concept_capacity == 0 ? 8 : sn->concept_capacity * 2;
        Concept *novos = realloc(sn->concepts,
                                 nova_capacidade * sizeof *novos);
        if (novos == NULL) {
            return 0;
        }
        sn->concepts = novos;
        sn->concept_capacity = nova_capacidade;
    }
    novo = &sn->concepts[sn->concept_count];
    novo->id = sn->next_id == 0 ? 1 : sn->next_id;
    snprintf(novo->name, sizeof novo->name, "%s", name);
    sn->next_id = novo->id + 1;
    sn->concept_count++;
    return novo->id;
}

/* Adiciona um nome a lista de saida se ainda nao estiver nela.
 * Devolve 1 se adicionou, 0 se ja existia ou nao cabe. */
static int adicionar_saida(char out[][64], int *total, int max_out,
                           const char *nome)
{
    int i;

    if (nome == NULL || nome[0] == '\0') {
        return 0;
    }
    for (i = 0; i < *total; i++) {
        if (strcmp(out[i], nome) == 0) {
            return 0;
        }
    }
    if (*total >= max_out) {
        return 0;
    }
    snprintf(out[*total], 64, "%s", nome);
    (*total)++;
    return 1;
}

/* Encontra conceitos associados a name (rede semantica + memoria).
 * Devolve a quantidade encontrada (ate max_out). */
int association_find(SemanticNet *sn, AssociativeMemory *am, const char *name,
                     char out[][64], int max_out)
{
    int total = 0;
    Concept *conceito;
    unsigned int i;

    if (name == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    /* Relacoes da rede semantica (nos dois sentidos). */
    if (sn != NULL && sn->relations != NULL) {
        conceito = buscar_conceito(sn, name);
        if (conceito != NULL) {
            for (i = 0; i < sn->relation_count; i++) {
                Relation *r = &sn->relations[i];
                Concept *outro = NULL;

                if (r->from_id == conceito->id) {
                    outro = buscar_conceito_por_id(sn, r->to_id);
                } else if (r->to_id == conceito->id) {
                    outro = buscar_conceito_por_id(sn, r->from_id);
                }
                if (outro != NULL) {
                    adicionar_saida(out, &total, max_out, outro->name);
                }
            }
        }
    }
    /* Associacoes da memoria associativa (por id de conceito). */
    if (am != NULL && am->items != NULL && sn != NULL) {
        conceito = buscar_conceito(sn, name);
        if (conceito != NULL) {
            for (i = 0; i < am->count; i++) {
                Association *assoc = &am->items[i];
                Concept *outro = NULL;

                if (assoc->a == conceito->id) {
                    outro = buscar_conceito_por_id(sn, assoc->b);
                } else if (assoc->b == conceito->id) {
                    outro = buscar_conceito_por_id(sn, assoc->a);
                }
                if (outro != NULL) {
                    adicionar_saida(out, &total, max_out, outro->name);
                }
            }
        }
    }
    return total;
}

/* Reforca a associacao entre dois conceitos. */
void association_strengthen(SemanticNet *sn, AssociativeMemory *am,
                            const char *a, const char *b, float amount)
{
    unsigned long id_a;
    unsigned long id_b;
    unsigned int i;

    if (sn == NULL || a == NULL || b == NULL || a[0] == '\0' ||
        b[0] == '\0') {
        return;
    }
    if (amount < 0.0f) {
        amount = 0.0f;
    }
    id_a = obter_ou_criar_conceito(sn, a);
    id_b = obter_ou_criar_conceito(sn, b);
    if (id_a == 0 || id_b == 0 || id_a == id_b) {
        return;
    }
    /* Rede semantica: reforca a relacao existente ou cria uma nova. */
    for (i = 0; i < sn->relation_count; i++) {
        Relation *r = &sn->relations[i];
        if ((r->from_id == id_a && r->to_id == id_b) ||
            (r->from_id == id_b && r->to_id == id_a)) {
            r->strength += amount;
            if (r->strength > 1.0f) {
                r->strength = 1.0f;
            }
            goto memoria;
        }
    }
    if (sn->relation_count >= sn->relation_capacity) {
        unsigned int nova_capacidade =
            sn->relation_capacity == 0 ? 8 : sn->relation_capacity * 2;
        Relation *novas = realloc(sn->relations,
                                  nova_capacidade * sizeof *novas);
        if (novas == NULL) {
            return;
        }
        sn->relations = novas;
        sn->relation_capacity = nova_capacidade;
    }
    {
        Relation *nova = &sn->relations[sn->relation_count];
        nova->from_id = id_a;
        nova->to_id = id_b;
        nova->type = REL_RELATED;
        nova->strength = amount > 1.0f ? 1.0f : amount;
        sn->relation_count++;
    }

memoria:
    /* Memoria associativa: reforca ou cria a associacao entre os ids. */
    if (am == NULL) {
        return;
    }
    for (i = 0; i < am->count; i++) {
        Association *assoc = &am->items[i];
        if ((assoc->a == id_a && assoc->b == id_b) ||
            (assoc->a == id_b && assoc->b == id_a)) {
            assoc->strength += amount;
            if (assoc->strength > 1.0f) {
                assoc->strength = 1.0f;
            }
            return;
        }
    }
    if (am->count >= am->capacity) {
        unsigned int nova_capacidade =
            am->capacity == 0 ? 8 : am->capacity * 2;
        Association *novos = realloc(am->items,
                                     nova_capacidade * sizeof *novos);
        if (novos == NULL) {
            return;
        }
        am->items = novos;
        am->capacity = nova_capacidade;
    }
    {
        Association *nova = &am->items[am->count];
        nova->a = id_a;
        nova->b = id_b;
        nova->strength = amount > 1.0f ? 1.0f : amount;
        am->count++;
    }
}
