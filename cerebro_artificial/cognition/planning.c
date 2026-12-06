/* planning.c - Planejamento (Etapa 5). Organiza objetivos e etapas. */
#include "cognition/planning.h"

#include <string.h>
#include <stdio.h>

/* Cria um plano a partir de um objetivo e de etapas separadas por ';'. */
Plan planning_create_plan(const char *goal, const char *steps_text)
{
    Plan p;
    const char *cursor;

    memset(&p, 0, sizeof p);
    if (goal != NULL) {
        snprintf(p.goal, sizeof p.goal, "%s", goal);
    } else {
        p.goal[0] = '\0';
    }
    p.step_count = 0;
    p.current_step = 0;
    if (steps_text == NULL) {
        return p;
    }
    cursor = steps_text;
    while (*cursor != '\0' && p.step_count < PLAN_MAX_STEPS) {
        const char *fim = cursor;
        size_t inicio = 0;
        size_t fim_parte;
        char passo[128];

        while (*fim != '\0' && *fim != ';') {
            fim++;
        }
        /* Remove espacos das pontas. */
        while (inicio < (size_t)(fim - cursor) &&
               (cursor[inicio] == ' ' || cursor[inicio] == '\t')) {
            inicio++;
        }
        fim_parte = (size_t)(fim - cursor);
        while (fim_parte > inicio &&
               (cursor[fim_parte - 1] == ' ' ||
                cursor[fim_parte - 1] == '\t')) {
            fim_parte--;
        }
        if (fim_parte > inicio) {
            size_t tamanho = fim_parte - inicio;
            if (tamanho >= sizeof passo) {
                tamanho = sizeof passo - 1;
            }
            memcpy(passo, cursor + inicio, tamanho);
            passo[tamanho] = '\0';
            snprintf(p.steps[p.step_count], sizeof p.steps[p.step_count],
                     "%s", passo);
            p.step_count++;
        }
        cursor = (*fim == ';') ? fim + 1 : fim;
    }
    return p;
}

/* Proximo passo do plano (NULL se acabou). */
const char *planning_next_step(Plan *p)
{
    if (p == NULL || p->current_step >= p->step_count) {
        return NULL;
    }
    return p->steps[p->current_step++];
}

/* 1 se o plano terminou. */
int planning_done(const Plan *p)
{
    if (p == NULL) {
        return 1;
    }
    return p->current_step >= p->step_count;
}
