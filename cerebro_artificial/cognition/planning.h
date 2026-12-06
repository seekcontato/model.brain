/* planning.h - Planejamento (Etapa 5). Organiza objetivos e etapas. */
#ifndef CEREBRO_PLANNING_H
#define CEREBRO_PLANNING_H

#define PLAN_MAX_STEPS 8

typedef struct {
    char goal[128];
    char steps[PLAN_MAX_STEPS][128];
    int step_count;
    int current_step;
} Plan;

/* Cria um plano a partir de um objetivo e de etapas separadas por ';'. */
Plan planning_create_plan(const char *goal, const char *steps_text);
/* Proximo passo do plano (NULL se acabou). */
const char *planning_next_step(Plan *p);
/* 1 se o plano terminou. */
int planning_done(const Plan *p);
#endif
