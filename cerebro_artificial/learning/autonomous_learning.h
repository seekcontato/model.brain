/* autonomous_learning.h - Aprendizado autonomo do Cerebro Neural.
 * O cerebro passa a aprender SOZINHO lendo textos em portugues, sem
 * o usuario ensinar fato por fato:
 *   - le arquivos .txt frase por frase (separa por ponto final,
 *     exclamacao, interrogacao ou quebra de linha) e aprende de cada
 *     frase: palavras novas no lexico (via brain_learn_text, que usa
 *     o Alfabeto Breg), fatos "X e Y" / "X sao Y" / "X de Y" na
 *     memoria semantica, episodios do texto e associacoes entre
 *     conceitos que aparecem juntos na mesma frase;
 *   - modo --auto: percorre todos os .txt de uma pasta e salva um
 *     checkpoint no final;
 *   - curiosidade: perguntas sem resposta viram lacunas de
 *     conhecimento (ver learning/knowledge_gap.h); quando um texto
 *     lido contem a resposta, a lacuna e resolvida.
 * Leitura em lotes: a cada AUTO_LOTE_FRASES frases validas o cerebro
 * faz um brain_tick (consolidacao/esquecimento), para nao travar o
 * chat em arquivos grandes. Nao inventa fatos: so registra o que
 * esta escrito no texto. Respeita os limites de seguranca
 * (neuronios, sinapses, RAM estimada e permissao de aprendizado);
 * se um limite e atingido, para e avisa.
 * Em pt-BR. */
#ifndef CEREBRO_AUTONOMOUS_LEARNING_H
#define CEREBRO_AUTONOMOUS_LEARNING_H

#include "core/brain.h"

/* Frases validas por lote entre brain_ticks durante a leitura. */
#define AUTO_LOTE_FRASES 50
/* Maximo de arquivos .txt processados por pasta no modo --auto. */
#define AUTO_MAX_ARQUIVOS 1000

typedef struct {
    unsigned int arquivos_lidos;
    unsigned int frases_lidas;   /* frases encontradas (validas ou nao) */
    unsigned int frases_validas; /* frases aprendidas de fato */
    unsigned int palavras_novas;
    unsigned int fatos_novos;
    unsigned int episodios_novos;
    unsigned int associacoes_novas;
    unsigned int lacunas_resolvidas;
    int parou_por_limite; /* 1 se parou por limite de seguranca */
    char motivo_limite[128];
} AutoLearnStats;

/* Zera as estatisticas. */
void auto_stats_init(AutoLearnStats *stats);

/* Aprende de um texto em memoria (varias linhas/frases). Devolve 1. */
int auto_learn_text(Brain *brain, const char *texto, AutoLearnStats *stats);

/* Aprende de um arquivo .txt. Devolve 1 se leu, 0 se nao abriu. */
int auto_learn_file(Brain *brain, const char *caminho,
                    AutoLearnStats *stats);

/* Modo autonomo: aprende de todos os .txt da pasta (ordem
 * alfabetica) e salva um checkpoint no final. dir_checkpoint NULL
 * usa "<pasta>/checkpoint". Mostra o progresso em pt-BR.
 * Devolve 1 se completou, 0 se nao abriu a pasta ou nao salvou. */
int auto_learn_folder(Brain *brain, const char *pasta,
                      const char *dir_checkpoint, AutoLearnStats *stats);

/* Registra uma pergunta sem resposta como lacuna de conhecimento.
 * Devolve 1 se registrou (ou se ja existia). */
int auto_register_gap(Brain *brain, const char *pergunta);

/* Extrai os fatos de um texto e verifica se resolvem lacunas abertas
 * (usado depois de /aprender). Devolve quantas lacunas resolveu. */
int auto_check_gaps_for_text(Brain *brain, const char *texto);

/* 1 se o texto parece uma pergunta. */
int auto_eh_pergunta(const char *texto);

/* Quantas lacunas estao abertas no momento. */
unsigned int auto_gaps_abertas(const Brain *brain);

/* Lista as lacunas abertas na saida padrao (comando /lacunas). */
void auto_listar_lacunas(const Brain *brain);

/* 1 se os limites de seguranca permitem continuar aprendendo.
 * Se nao, escreve o motivo em motivo (quando nao NULL). */
int auto_limites_ok(const Brain *brain, char *motivo, size_t motivo_tamanho);

#endif
