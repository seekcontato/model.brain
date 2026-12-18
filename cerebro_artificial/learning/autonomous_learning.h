/* autonomous_learning.h - Aprendizado autonomo do Cerebro Neural.
 * O cerebro passa a aprender SOZINHO lendo textos em portugues, sem
 * o usuario ensinar fato por fato:
 *   - le arquivos .txt frase por frase (separa por ponto final,
 *     exclamacao, interrogacao ou quebra de linha) e aprende de cada
 *     frase: palavras novas no lexico (via brain_learn_text, que usa
 *     Alfabeto Breg), fatos "X e Y" / "X sao Y" / "X de Y",
 *     "X faz parte de Y" e a declaração estrita "X é sigla de Y" na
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
#include "memory/semantic_memory.h"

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

/* Fato extraido de uma frase (sujeito/relacao/objeto em minusculas), com tipo
 * explícito do sujeito quando houver uma declaração exata reconhecida. */
typedef struct {
    char subject[64];
    char relation[32];
    char object[64];
    SemanticEntityType subject_type;
} AutoFato;

/* Extrai ate max_fatos fatos de uma frase ("X é Y" / "X são Y" /
 * "X de Y" / "X faz parte de Y" / "X é sigla de Y"). A forma de sigla
 * exige um token no alias, 1–2 no destino, é direcional e tem tipo Unknown.
 * So registra o que esta escrito;
 * frases com marcador lexical conhecido de negação retornam zero, pois
 * AutoFato não representa polaridade. Devolve a quantidade. */
int auto_extrair_fatos(const char *frase, AutoFato *fatos, int max_fatos);

/* Verifica lacunas a partir do conjunto de fatos da mesma frase, incluindo
 * associação tipada entre contexto e candidato. */
int auto_check_gaps_for_facts(Brain *brain, const AutoFato *fatos,
                              int n_fatos);

/* Divide a frase em palavras minusculas (ate max_tokens).
 * Devolve a quantidade. */
int auto_tokenizar(const char *frase, char tokens[][64], int max_tokens);

/* 1 se a frase contem um marcador lexical conhecido de negacao; nesses
 * casos, extração afirmativa e resolução automática de lacunas são
 * ignoradas conservadoramente. Não interpreta escopo. */
int auto_frase_contem_negacao(const char *frase);

/* 1 se a palavra tem conteudo para associacao (nao e stopword). */
int auto_eh_palavra_conteudo(const char *palavra);

/* Associa os conceitos de conteudo de uma frase (palavras vizinhas). */
void auto_associar_frase(Brain *brain, const char *frase);

/* Como auto_associar_frase, mas conta quantas associacoes sao novas e
 * quantas foram reforcadas (parametros NULL sao ignorados). */
void auto_associar_frase_contando(Brain *brain, const char *frase,
                                  unsigned int *novas,
                                  unsigned int *reforcadas);

/* 1 se a frase vale a pena aprender (ao menos 4 bytes, ao menos uma
 * letra e ao menos 2 palavras). */
int auto_frase_valida(const char *s);

/* Callback de iteracao de frases: recebe uma frase valida e devolve
 * 1 para continuar ou 0 para parar a iteracao. */
typedef int (*AutoFraseCb)(const char *frase, void *ctx);

/* Percorre as frases validas de um texto em memoria chamando cb para
 * cada uma. Devolve quantas frases validas foram visitadas. */
unsigned int auto_percorrer_frases_texto(const char *texto, AutoFraseCb cb,
                                         void *ctx);

/* Percorre as frases validas de um arquivo .txt chamando cb para cada
 * uma. Devolve quantas frases validas foram visitadas (0 se nao abriu
 * o arquivo). */
unsigned int auto_percorrer_frases_arquivo(const char *caminho,
                                           AutoFraseCb cb, void *ctx);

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

/* Verifica antes da alocacao um crescimento da rede adaptativa e dos
 * bindings lexicais, somando os recursos de todas as regioes. A API publica
 * sincroniza a leitura com brain->lock. */
int auto_limites_crescimento_ok(const Brain *brain,
                                unsigned int novos_neuronios,
                                unsigned int novas_sinapses,
                                unsigned int novos_bindings,
                                char *motivo, size_t motivo_tamanho);

/* Variante interna: usar somente quando brain->lock ja estiver retido. */
int auto_limites_crescimento_ok_locked(const Brain *brain,
                                      unsigned int novos_neuronios,
                                      unsigned int novas_sinapses,
                                      unsigned int novos_bindings,
                                      char *motivo, size_t motivo_tamanho);

#endif
