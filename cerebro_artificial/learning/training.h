/* training.h - Modo TREINO do Cerebro Neural.
 *
 * O /treinar usa os arquivos .txt COMO UM TREINO, nao so como leitura:
 * varias epocas sobre o mesmo texto, com reforco hebbiano do que se
 * repete (o que aparece mais vezes fica mais forte; o que aparece uma
 * vez so fica fraco), previsao autorregressiva treinada no corpus e
 * consolidacao dos padroes repetidos da memoria episodica para a
 * memoria semantica.
 *
 * UM UNICO CEREBRO COMPARTILHADO: o treino atualiza as MESMAS redes
 * que o chat usa (lexical, semantica, autorregressiva, associacoes,
 * memoria episodica/semantica). Nao ha modelo separado nem copia do
 * cerebro para o treino, e nada de modelo externo (nao e GGUF, Qwen
 * ou LFM): e o cerebro neural do proprio projeto. O que o cerebro
 * aprende conversando alimenta o mesmo cerebro que o treino alimenta,
 * e vice-versa.
 *
 * Treino em etapas (para arquivos grandes e para o telefone): o
 * arquivo e processado em etapas de N frases, com checkpoint do
 * cerebro + estado do treino salvos entre as etapas. Dá para parar
 * (Ctrl+C ou limite de etapas) e continuar depois com /retomar, sem
 * recomecar do zero: o treino volta exatamente da frase e da epoca
 * onde parou.
 *
 * Medida de progresso por epoca: acerto da previsao da proxima
 * palavra (top-1 do modelo autorregressivo) numa amostra determinista
 * do proprio corpus, e confianca media dos fatos. O acerto salta da
 * base (antes do treino) para a epoca 1 e se mantem; a confianca media
 * cresce a cada epoca, porque cada repeticao soma confianca.
 *
 * Respeita os limites do plano (neuronios, sinapses, RAM estimada,
 * permissao de aprendizado e orcamento de energia): se um limite for
 * atingido, o treino pausa com o estado salvo e avisa o motivo.
 * Em pt-BR. */
#ifndef CEREBRO_TRAINING_H
#define CEREBRO_TRAINING_H

#include "core/brain.h"

/* Epocas padrao quando o usuario nao informa. */
#define TRAIN_EPOCAS_PADRAO 3
/* Frases por etapa padrao (tamanho da etapa). */
#define TRAIN_FRASES_POR_ETAPA_PADRAO 200
/* Maximo de epocas com medida registrada (o /treinar limita a este). */
#define TRAIN_MAX_EPOCAS_MEDIDAS 16
/* Maximo de fatos distintos acompanhados na tabela de repeticao. */
#define TRAIN_MAX_FATOS_REPETIDOS 4096
/* Tamanho da amostra de bigramas na avaliacao de previsao. */
#define TRAIN_AMOSTRA_AVALIACAO 200
/* Frases por lote entre ticks durante o treino. */
#define TRAIN_LOTE_FRASES 50

typedef struct {
    /* Posicao do treino (persistida no estado). */
    unsigned int epocas_total;
    unsigned int epoca_atual; /* 1-based; 0 = nunca iniciado */
    unsigned int frase_idx; /* frases validas ja processadas na epoca atual */
    unsigned int frases_por_epoca;
    unsigned int frases_por_etapa;
    unsigned int etapas_feitas;
    char arquivo[1024]; /* arquivo treinado (para o relatorio) */
    /* Totais acumulados do treino. */
    unsigned int frases_processadas;
    unsigned int palavras_novas;
    unsigned int fatos_novos;
    unsigned int fatos_consolidados;
    unsigned int associacoes_novas;
    unsigned int associacoes_reforcadas;
    /* Bandas de confianca dos fatos (foto atual). */
    unsigned int fatos_fracos; /* confianca < 0.7 */
    unsigned int fatos_fortes; /* confianca >= 0.8 */
    double confianca_media_fatos;
    double confianca_base; /* confianca media antes do treino */
    /* Progresso por epoca. */
    double acerto_base; /* previsao antes do treino (-1 = nao medido) */
    double acertos_epoca[TRAIN_MAX_EPOCAS_MEDIDAS];
    double confianca_epoca[TRAIN_MAX_EPOCAS_MEDIDAS];
    unsigned int n_acertos; /* epocas medidas */
    double acerto_final;
    double energia_inicio;
    double energia_fim;
    int concluido;
    int parou_por_limite;
    int parou_por_etapas;
    char motivo[128];
    /* Bases para medir "novos" desde o inicio do treino (internos,
     * persistidos no estado). */
    unsigned int palavras_no_inicio;
    unsigned int fatos_no_inicio;
} TrainStats;

/* Zera as estatisticas. */
void train_stats_init(TrainStats *stats);

/* Treina o cerebro com o arquivo, em epocas, no diretorio de treino
 * (dir_treino NULL usa "treino_<nome-do-arquivo>"). Se o diretorio
 * ja tiver um estado de treino do MESMO arquivo, retoma de onde
 * parou em vez de recomecar. max_etapas 0 = sem limite (treina ate
 * o fim); com limite, pausa apos tantas etapas com o estado salvo.
 * Devolve 1 se terminou ou pausou de forma controlada (ver
 * stats->concluido / stats->parou_por_limite / parou_por_etapas),
 * 0 se falhou (arquivo invalido, diretorio de outro arquivo,
 * checkpoint corrompido ou falha ao salvar). */
int train_treinar(Brain *brain, const char *arquivo, unsigned int epocas,
                  unsigned int frases_por_etapa, const char *dir_treino,
                  unsigned int max_etapas, TrainStats *stats);

/* Retoma o treino salvo em dir_treino (estado + checkpoint).
 * max_etapas 0 = sem limite. Devolve 1 se ok (terminou ou pausou),
 * 0 se nao ha estado valido no diretorio. */
int train_retomar(Brain *brain, const char *dir_treino,
                  unsigned int max_etapas, TrainStats *stats);

/* Avalia a previsao da proxima palavra no corpus: fracao de acertos
 * do top-1 do modelo autorregressivo numa amostra determinista de
 * ate amostra_max bigramas do arquivo. Nao treina, so mede.
 * Devolve -1.0 se nao conseguiu ler o arquivo ou nao ha bigramas. */
double train_avaliar(Brain *brain, const char *arquivo,
                     unsigned int amostra_max);

/* Monta o diretorio padrao de treino para um arquivo
 * ("treino_<nome-base>"). */
void train_dir_padrao(const char *arquivo, char *dst, size_t dst_size);

/* Imprime o relatorio final do treino na saida padrao. */
void train_mostrar_relatorio(const TrainStats *stats, const char *arquivo);

#endif
