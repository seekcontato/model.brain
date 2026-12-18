/* experience.h - Experiencias para o aprendizado continuo (Etapa 6).
 * Nem toda conversa e um alvo correto de treino: fatos, hipoteses,
 * previsoes e feedback confirmado sao tipos diferentes. */
#ifndef CEREBRO_EXPERIENCE_H
#define CEREBRO_EXPERIENCE_H

#define EXP_FACT     0
#define EXP_HYPOTHESIS 1
#define EXP_PREDICTION 2
#define EXP_FEEDBACK 3
#define EXP_INTERACTION 4

typedef struct {
    char text[256];
    int kind;            /* EXP_* */
    float reward;        /* -1.0 a 1.0 (feedback) */
    unsigned long tick;
} Experience;

typedef struct {
    Experience *items;
    unsigned int count;
    unsigned int capacity;
} ExperienceLog;

ExperienceLog *experience_log_create(void);
void experience_log_destroy(ExperienceLog *log);
/* Registra uma experiencia. Devolve 1 se ok. */
int experience_add(ExperienceLog *log, const char *text, int kind,
                   float reward, unsigned long tick);
unsigned int experience_count(const ExperienceLog *log);
/* Quantas experiencias de feedback confirmado existem. */
unsigned int experience_feedback_count(const ExperienceLog *log);
#endif
