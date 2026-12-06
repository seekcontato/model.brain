/* synapse.h - Sinapse: conexao entre dois neuronios (Etapa 1). */
#ifndef CEREBRO_SYNAPSE_H
#define CEREBRO_SYNAPSE_H

typedef struct {
    unsigned long source_id;
    unsigned long target_id;
    float weight;          /* peso sinaptico: -1.0 a 1.0 */
    float strength;        /* forca da conexao: 0.0 a 1.0 */
    float learning_rate;   /* taxa de modificacao */
    unsigned long activations; /* historico de ativacao */
    int active;            /* 1 = ativa, 0 = inativa */
} Synapse;

Synapse synapse_create(unsigned long source_id, unsigned long target_id,
                       float weight);
/* Fortalece a sinapse (aprendizado). Devolve a nova forca. */
float synapse_strengthen(Synapse *s, float delta);
/* Enfraquece a sinapse (esquecimento). Devolve a nova forca. */
float synapse_weaken(Synapse *s, float delta);
/* Registra uma ativacao no historico. */
void synapse_record_activation(Synapse *s);
/* Desativa a sinapse sem apaga-la. */
void synapse_deactivate(Synapse *s);

#endif
