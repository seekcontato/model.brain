/* training.c - Modo TREINO do Cerebro Neural.
 * Implementacao conforme learning/training.h. O treino trabalha
 * SEMPRE sobre o cerebro passado (o mesmo do chat): nao ha copia
 * nem modelo separado.
 *
 * Como funciona, por frase:
 * - Epoca 1: aprendizado completo (chars, lexico, semantica,
 *   autorregressao, episodio, padrao distribuido, associacoes) com
 *   os fatos entrando FRACOS (confianca 0.6 na primeira vista).
 * - Epocas 2+: so reforco: os mesmos subsistemas sao treinados de
 *   novo (bigramas somam, palavras somam usos/forca, associacoes
 *   somam forca), sem criar episodio nem padrao novo. Repetir nao e
 *   decorar: e fortalecer o que ja existe.
 * - Fim de cada epoca: consolidacao (a existente, em
 *   memory/consolidation.c) + reforco por repeticao: cada ocorrencia
 *   de um fato alem da primeira soma +0.10 de confianca (maximo
 *   0.95). Um fato visto uma vez so fica em 0.6; um fato repetido
 *   sobe epoca apos epoca.
 *
 * Em pt-BR. */
#include "learning/training.h"

#include "language/autoregressive.h"
#include "language/lexical_network.h"
#include "language/semantic_network.h"
#include "learning/autonomous_learning.h"
#include "learning/experience.h"
#include "memory/associative_memory.h"
#include "memory/consolidation.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "metabolism/cognitive_metabolism.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

/* Confianca de um fato na primeira vista (fraco). */
#define TREINO_CONFIANCA_INICIAL 0.6f
/* Confianca somada por ocorrencia alem da primeira. */
#define TREINO_REFORCO_FATO 0.10f
/* Teto da confianca por repeticao (nunca chega a 1.0 por treino). */
#define TREINO_CONFIANCA_MAXIMA 0.95f
/* Energia minima para continuar treinando (0.0 a 1.0). */
#define TREINO_ENERGIA_MINIMA 0.05f
/* Energia gasta por lote de treino. */
#define TREINO_GASTO_ENERGIA_LOTE 0.002f
/* Taxa da plasticidade Hebbiana aplicada por lote. */
#define TREINO_TAXA_PLASTICIDADE 0.05f

/* ---------- Tabela de repeticao de fatos ---------- */

typedef struct {
    char subject[64];
    char relation[32];
    char object[64];
    unsigned int vezes; /* ocorrencias acumuladas no treino */
    unsigned int vezes_reforcadas; /* ocorrencias ja viradas em confianca */
} FatoTreino;

/* ---------- Contexto interno do treino ---------- */

typedef struct {
    Brain *brain;
    TrainStats *stats;
    char arquivo[1024];
    char dir[1024];
    char dir_checkpoint[1100];
    unsigned int max_etapas;
    unsigned int etapas_nesta_invocacao;
    FatoTreino *fatos;
    unsigned int n_fatos;
    unsigned int cap_fatos;
    /* Posicao dentro da epoca atual (nesta invocacao). */
    unsigned long visitadas; /* frases validas visitadas na passada */
    unsigned long skip; /* frases a pular (retomada) */
    int epoca_eh_primeira;
    unsigned int frases_na_etapa;
    int parar; /* 1 = encerrar com o estado salvo */
    int parou_limite;
    int parou_etapas;
    int falhou_salvar;
    char motivo[128];
} TreinoCtx;

/* ---------- Utilidades ---------- */

void train_stats_init(TrainStats *stats)
{
    if (stats == NULL) {
        return;
    }
    memset(stats, 0, sizeof *stats);
    stats->acerto_base = -1.0;
    stats->acerto_final = -1.0;
}

void train_dir_padrao(const char *arquivo, char *dst, size_t dst_size)
{
    const char *base = arquivo;
    const char *p = NULL;
    char limpo[256];
    size_t n = 0;
    size_t i = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (arquivo == NULL || arquivo[0] == '\0') {
        snprintf(dst, dst_size, "treino");
        return;
    }
    for (p = arquivo; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    /* Nome base ate a extensao, so com [a-z0-9_]. */
    for (i = 0; base[i] != '\0' && n + 1 < sizeof limpo; i++) {
        char c = base[i];

        if (c == '.') {
            break;
        }
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_') {
            limpo[n++] = c;
        } else {
            limpo[n++] = '_';
        }
    }
    limpo[n] = '\0';
    if (n == 0) {
        snprintf(dst, dst_size, "treino");
        return;
    }
    snprintf(dst, dst_size, "treino_%s", limpo);
}

/* Foto atual das bandas de confianca dos fatos (fracos/fortes/media). */
static void treino_atualizar_bandos(TreinoCtx *ctx)
{
    Brain *brain = ctx->brain;
    TrainStats *st = ctx->stats;
    unsigned int i = 0;
    double soma = 0.0;

    st->fatos_fracos = 0;
    st->fatos_fortes = 0;
    st->confianca_media_fatos = 0.0;
    if (brain->semmem == NULL) {
        return;
    }
    for (i = 0; i < brain->semmem->count; i++) {
        float conf = brain->semmem->facts[i].confidence;

        soma += (double)conf;
        if (conf < 0.7f) {
            st->fatos_fracos++;
        } else if (conf >= 0.8f) {
            st->fatos_fortes++;
        }
    }
    if (brain->semmem->count > 0) {
        st->confianca_media_fatos =
            soma / (double)brain->semmem->count;
    }
}

/* ---------- Tabela de repeticao ---------- */

/* Registra uma ocorrencia de um fato (cria com vezes=1 na primeira
 * vista; a primeira vista ja nasce como "reforcada" porque ela e a
 * propria origem do fato fraco — so o que se REPETE reforca). */
static void registrar_repeticao(TreinoCtx *ctx, const AutoFato *fato)
{
    unsigned int i = 0;

    for (i = 0; i < ctx->n_fatos; i++) {
        if (strcmp(ctx->fatos[i].subject, fato->subject) == 0 &&
            strcmp(ctx->fatos[i].relation, fato->relation) == 0 &&
            strcmp(ctx->fatos[i].object, fato->object) == 0) {
            ctx->fatos[i].vezes++;
            return;
        }
    }
    if (ctx->n_fatos >= TRAIN_MAX_FATOS_REPETIDOS) {
        return;
    }
    if (ctx->n_fatos >= ctx->cap_fatos) {
        unsigned int nova = ctx->cap_fatos == 0 ? 64 : ctx->cap_fatos * 2;
        FatoTreino *novo = realloc(ctx->fatos, nova * sizeof(FatoTreino));

        if (novo == NULL) {
            return;
        }
        ctx->fatos = novo;
        ctx->cap_fatos = nova;
    }
    snprintf(ctx->fatos[ctx->n_fatos].subject,
             sizeof ctx->fatos[ctx->n_fatos].subject, "%.63s",
             fato->subject);
    snprintf(ctx->fatos[ctx->n_fatos].relation,
             sizeof ctx->fatos[ctx->n_fatos].relation, "%.31s",
             fato->relation);
    snprintf(ctx->fatos[ctx->n_fatos].object,
             sizeof ctx->fatos[ctx->n_fatos].object, "%.63s",
             fato->object);
    ctx->fatos[ctx->n_fatos].vezes = 1;
    ctx->fatos[ctx->n_fatos].vezes_reforcadas = 1;
    ctx->n_fatos++;
}

/* ---------- Aprendizado de uma frase ---------- */

/* Extrai os fatos da frase e os registra (cria fraco ou conta a
 * repeticao). Devolve quantos fatos foram extraidos. */
static int treino_fatos_da_frase(TreinoCtx *ctx, const char *frase,
                                 int primeira_vez)
{
    Brain *brain = ctx->brain;
    AutoFato fatos[2];
    int n_fatos = 0;
    int i = 0;

    n_fatos = auto_extrair_fatos(frase, fatos, 2);
    for (i = 0; i < n_fatos; i++) {
        float conf = semmem_fact_confidence(brain->semmem,
                                            fatos[i].subject,
                                            fatos[i].relation,
                                            fatos[i].object);
        if (conf < 0.0f) {
            /* Fato novo: entra fraco (primeira vista). */
            if (semmem_add_fact_typed(
                    brain->semmem, fatos[i].subject, fatos[i].relation,
                    fatos[i].object, TREINO_CONFIANCA_INICIAL,
                    fatos[i].subject_type)) {
                if (primeira_vez) {
                    if (strcmp(fatos[i].relation, "são") == 0) {
                        semnet_add_relation(brain->semnet,
                                            fatos[i].subject,
                                            fatos[i].object, REL_IS_A,
                                            TREINO_CONFIANCA_INICIAL);
                    } else if (strcmp(fatos[i].relation, "de") == 0 ||
                               strcmp(fatos[i].relation,
                                      "faz parte de") == 0) {
                        semnet_add_relation(brain->semnet,
                                            fatos[i].subject,
                                            fatos[i].object, REL_PART_OF,
                                            TREINO_CONFIANCA_INICIAL);
                    }
                }
            }
        } else if (fatos[i].subject_type != SEMANTIC_ENTITY_UNKNOWN) {
            /* Uma declaração explícita pode tipar um fato já existente. */
            semmem_add_fact_typed(brain->semmem, fatos[i].subject,
                                  fatos[i].relation, fatos[i].object, conf,
                                  fatos[i].subject_type);
        }
        registrar_repeticao(ctx, &fatos[i]);
    }
    /* Curiosidade: usa fatos correlacionados da mesma frase. */
    if (!auto_frase_contem_negacao(frase) && strchr(frase, '?') == NULL) {
        (void)auto_check_gaps_for_facts(brain, fatos, n_fatos);
    }
    return n_fatos;
}

/* Epocas 2+: so reforco (definida abaixo; usada pela epoca 1 quando a
 * frase ja e conhecida). */
static void treinar_frase_reforco(TreinoCtx *ctx, const char *frase);

/* Epoca 1: aprendizado completo da frase. Se o episodio ja existe
 * (o arquivo ja foi lido antes, em outro treino ou /ler), trata
 * como reforco para nao duplicar episodios. */
static void treinar_frase_nova(TreinoCtx *ctx, const char *frase)
{
    Brain *brain = ctx->brain;
    char achados[1][256];
    char episodio[300];

    if (episodic_search(brain->episodic, frase, achados, 1) > 0) {
        treinar_frase_reforco(ctx, frase);
        return;
    }
    charnet_train_text(brain->chars, frase);
    lexicon_learn_text(brain->lexicon, frase);
    semnet_learn_sentence(brain->semnet, frase);
    autoreg_train_text(brain->autoreg, frase);
    treino_fatos_da_frase(ctx, frase, 1);
    /* Episodio com importancia 0.5: abaixo do limiar de consolidacao
     * (0.7). No treino, a promocao de episodio para fato semantico
     * acontece por REPETICAO (fim da epoca), nao automatica: um fato
     * visto uma vez so nao vira conhecimento forte sozinho. */
    snprintf(episodio, sizeof episodio, "Aprendeu: %.280s", frase);
    episodic_add(brain->episodic, episodio, brain->tick, 0.5f);
    experience_add(brain->experiences, frase, EXP_FACT, 0.9f, brain->tick);
    brain_distmem_store_text(brain, frase, 0.9f);
    {
        unsigned int novas = 0;
        unsigned int reforcadas = 0;

        auto_associar_frase_contando(brain, frase, &novas, &reforcadas);
        ctx->stats->associacoes_novas += novas;
        ctx->stats->associacoes_reforcadas += reforcadas;
    }
}

/* Epocas 2+: so reforco, sem episodio nem padrao novo. Repetir
 * fortalece o que ja existe (bigramas, usos/forca das palavras,
 * relacoes, associacoes); nao decora a frase de novo. */
static void treinar_frase_reforco(TreinoCtx *ctx, const char *frase)
{
    Brain *brain = ctx->brain;

    charnet_train_text(brain->chars, frase);
    lexicon_learn_text(brain->lexicon, frase);
    semnet_learn_sentence(brain->semnet, frase);
    autoreg_train_text(brain->autoreg, frase);
    treino_fatos_da_frase(ctx, frase, 0);
    {
        unsigned int novas = 0;
        unsigned int reforcadas = 0;

        auto_associar_frase_contando(brain, frase, &novas, &reforcadas);
        ctx->stats->associacoes_novas += novas;
        ctx->stats->associacoes_reforcadas += reforcadas;
    }
}

/* ---------- Avaliacao da previsao (medida de progresso) ---------- */

typedef struct {
    Brain *brain;
    unsigned long total; /* bigramas no corpus */
    unsigned long pos; /* posicao atual do bigrama */
    unsigned long passo; /* stride da amostra */
    unsigned long amostra_max;
    unsigned long amostrados;
    unsigned long certos;
} AvalCtx;

/* Conta os bigramas de uma frase (primeira passada). */
static int avaliar_contar_cb(const char *frase, void *ctx_raw)
{
    AvalCtx *ctx = (AvalCtx *)ctx_raw;
    char tokens[32][64];
    int ntok = auto_tokenizar(frase, tokens, 32);

    if (ntok > 1) {
        ctx->total += (unsigned long)(ntok - 1);
    }
    return 1;
}

/* Mede os acertos nos bigramas amostrados (segunda passada). */
static int avaliar_medir_cb(const char *frase, void *ctx_raw)
{
    AvalCtx *ctx = (AvalCtx *)ctx_raw;
    char tokens[32][64];
    int ntok = auto_tokenizar(frase, tokens, 32);
    int i = 0;

    for (i = 0; i + 1 < ntok; i++) {
        int amostrar = 0;

        if (ctx->passo == 0) {
            amostrar = 1;
        } else if (ctx->pos % ctx->passo == 0 &&
                   ctx->amostrados < ctx->amostra_max) {
            amostrar = 1;
        }
        if (amostrar) {
            char previstas[1][64];
            float probs[1];
            int n = autoreg_predict_next(ctx->brain->autoreg, tokens[i],
                                         previstas, probs, 1);

            ctx->amostrados++;
            if (n == 1 && strcmp(previstas[0], tokens[i + 1]) == 0) {
                ctx->certos++;
            }
        }
        ctx->pos++;
    }
    return 1;
}

double train_avaliar(Brain *brain, const char *arquivo,
                     unsigned int amostra_max)
{
    AvalCtx ctx;

    if (brain == NULL || arquivo == NULL || arquivo[0] == '\0') {
        return -1.0;
    }
    if (amostra_max == 0) {
        amostra_max = TRAIN_AMOSTRA_AVALIACAO;
    }
    memset(&ctx, 0, sizeof ctx);
    ctx.brain = brain;
    ctx.amostra_max = amostra_max;
    auto_percorrer_frases_arquivo(arquivo, avaliar_contar_cb, &ctx);
    if (ctx.total == 0) {
        return -1.0;
    }
    ctx.passo = ctx.total / amostra_max;
    if (ctx.passo == 0) {
        ctx.passo = 1;
    }
    auto_percorrer_frases_arquivo(arquivo, avaliar_medir_cb, &ctx);
    if (ctx.amostrados == 0) {
        return 0.0;
    }
    return (double)ctx.certos / (double)ctx.amostrados;
}

/* ---------- Fim de epoca: consolidacao ---------- */

/* Consolida a epoca: roda a consolidacao existente (reforca padroes
 * importantes e promove episodios importantes) e reforca por
 * repeticao cada fato com ocorrencias novas alem da primeira.
 * Devolve quantos fatos foram consolidados/reforcados. */
static unsigned int treino_fim_epoca(TreinoCtx *ctx)
{
    Brain *brain = ctx->brain;
    unsigned int fatos_antes = 0;
    unsigned int consolidados = 0;
    unsigned int i = 0;

    fatos_antes = semmem_count(brain->semmem);
    consolidation_run(brain->distmem, brain->episodic, brain->semmem,
                      brain->tick);
    consolidados = semmem_count(brain->semmem) - fatos_antes;
    for (i = 0; i < ctx->n_fatos; i++) {
        FatoTreino *f = &ctx->fatos[i];
        unsigned int extra = 0;
        float conf = 0.0f;
        float alvo = 0.0f;

        if (f->vezes <= f->vezes_reforcadas) {
            continue;
        }
        extra = f->vezes - f->vezes_reforcadas;
        conf = semmem_fact_confidence(brain->semmem, f->subject,
                                      f->relation, f->object);
        if (conf < 0.0f) {
            f->vezes_reforcadas = f->vezes;
            continue;
        }
        alvo = conf + TREINO_REFORCO_FATO * (float)extra;
        if (alvo > TREINO_CONFIANCA_MAXIMA) {
            alvo = TREINO_CONFIANCA_MAXIMA;
        }
        if (alvo > conf) {
            semmem_reinforce_fact(brain->semmem, f->subject, f->relation,
                                  f->object, alvo - conf);
            consolidados++;
        }
        f->vezes_reforcadas = f->vezes;
    }
    wordgen_collect(brain->wordgen);
    treino_atualizar_bandos(ctx);
    return consolidados;
}

/* ---------- Persistencia do estado do treino ---------- */

/* Divide uma linha em campos separados por '|'. Devolve nº de campos. */
static int dividir_campos(char *linha, char *campos[], int max_campos)
{
    int n = 0;
    char *p = linha;

    if (max_campos <= 0) {
        return 0;
    }
    campos[n++] = p;
    while (n < max_campos && (p = strchr(p, '|')) != NULL) {
        *p = '\0';
        p++;
        campos[n++] = p;
    }
    return n;
}

/* Salva o checkpoint do cerebro e o estado do treino (estado.txt, via
 * temporario + rename). Devolve 1 se ok. O motivo da falha vai para
 * ctx->motivo. */
static int treino_salvar_estado(TreinoCtx *ctx)
{
    TrainStats *st = ctx->stats;
    Brain *brain = ctx->brain;
    char caminho[1200];
    char caminho_tmp[1200];
    FILE *f = NULL;
    unsigned int i = 0;

    /* Contadores derivados (desde o inicio do treino). */
    st->palavras_novas =
        lexicon_count(brain->lexicon) - st->palavras_no_inicio;
    st->fatos_novos = semmem_count(brain->semmem) - st->fatos_no_inicio;
    st->energia_fim = brain->metabolism != NULL
                          ? (double)brain->metabolism->energy
                          : 1.0;

    /* 1. Checkpoint do cerebro (primeiro: o estado so vale com ele). */
    if (!brain_save(brain, ctx->dir_checkpoint)) {
        snprintf(ctx->motivo, sizeof ctx->motivo,
                 "não consegui salvar o checkpoint em \"%.80s\"",
                 ctx->dir_checkpoint);
        return 0;
    }
    /* 2. Estado do treino. */
    snprintf(caminho, sizeof caminho, "%s/estado.txt", ctx->dir);
    snprintf(caminho_tmp, sizeof caminho_tmp, "%s/estado.txt.tmp",
             ctx->dir);
    f = fopen(caminho_tmp, "w");
    if (f == NULL) {
        snprintf(ctx->motivo, sizeof ctx->motivo,
                 "não consegui escrever o estado em \"%.80s\"", caminho_tmp);
        return 0;
    }
    fprintf(f, "# treino-estado v1 (gerado por /treinar; nao edite)\n");
    fprintf(f, "arquivo=%s\n", ctx->arquivo);
    fprintf(f, "epocas_total=%u\n", st->epocas_total);
    fprintf(f, "epoca_atual=%u\n", st->epoca_atual);
    fprintf(f, "frase_idx=%u\n", st->frase_idx);
    fprintf(f, "frases_por_epoca=%u\n", st->frases_por_epoca);
    fprintf(f, "frases_por_etapa=%u\n", st->frases_por_etapa);
    fprintf(f, "frases_na_etapa=%u\n", ctx->frases_na_etapa);
    fprintf(f, "etapas_feitas=%u\n", st->etapas_feitas);
    fprintf(f, "frases_processadas=%u\n", st->frases_processadas);
    fprintf(f, "palavras_novas=%u\n", st->palavras_novas);
    fprintf(f, "fatos_novos=%u\n", st->fatos_novos);
    fprintf(f, "fatos_consolidados=%u\n", st->fatos_consolidados);
    fprintf(f, "associacoes_novas=%u\n", st->associacoes_novas);
    fprintf(f, "associacoes_reforcadas=%u\n", st->associacoes_reforcadas);
    fprintf(f, "fatos_fracos=%u\n", st->fatos_fracos);
    fprintf(f, "fatos_fortes=%u\n", st->fatos_fortes);
    fprintf(f, "confianca_media=%.4f\n", st->confianca_media_fatos);
    fprintf(f, "confianca_base=%.4f\n", st->confianca_base);
    fprintf(f, "acerto_base=%.4f\n", st->acerto_base);
    for (i = 0; i < st->n_acertos; i++) {
        fprintf(f, "acerto_epoca_%u=%.4f\n", i + 1, st->acertos_epoca[i]);
        fprintf(f, "confianca_epoca_%u=%.4f\n", i + 1,
                st->confianca_epoca[i]);
    }
    fprintf(f, "acerto_final=%.4f\n", st->acerto_final);
    fprintf(f, "energia_inicio=%.4f\n", st->energia_inicio);
    fprintf(f, "energia_fim=%.4f\n", st->energia_fim);
    fprintf(f, "concluido=%d\n", st->concluido ? 1 : 0);
    fprintf(f, "parou_por_limite=%d\n", st->parou_por_limite ? 1 : 0);
    fprintf(f, "parou_por_etapas=%d\n", st->parou_por_etapas ? 1 : 0);
    fprintf(f, "motivo=%s\n", st->motivo);
    fprintf(f, "palavras_no_inicio=%u\n", st->palavras_no_inicio);
    fprintf(f, "fatos_no_inicio=%u\n", st->fatos_no_inicio);
    for (i = 0; i < ctx->n_fatos; i++) {
        fprintf(f, "fato|%s|%s|%s|%u|%u\n", ctx->fatos[i].subject,
                ctx->fatos[i].relation, ctx->fatos[i].object,
                ctx->fatos[i].vezes, ctx->fatos[i].vezes_reforcadas);
    }
    /* Pares autorregressivos (o checkpoint nao os salva). */
    if (brain->autoreg != NULL) {
        for (i = 0; i < brain->autoreg->count; i++) {
            WordEntry *prev = lexicon_find_by_id(
                brain->lexicon, brain->autoreg->pairs[i].prev_id);
            WordEntry *next = lexicon_find_by_id(
                brain->lexicon, brain->autoreg->pairs[i].next_id);

            if (prev == NULL || next == NULL) {
                continue;
            }
            fprintf(f, "bigrama|%s|%s|%lu\n", prev->word, next->word,
                    brain->autoreg->pairs[i].count);
        }
    }
    /* Associacoes (o checkpoint nao as salva). */
    if (brain->assoc != NULL) {
        for (i = 0; i < brain->assoc->count; i++) {
            WordEntry *a = lexicon_find_by_id(
                brain->lexicon, brain->assoc->items[i].a);
            WordEntry *b = lexicon_find_by_id(
                brain->lexicon, brain->assoc->items[i].b);

            if (a == NULL || b == NULL) {
                continue;
            }
            fprintf(f, "assoc|%s|%s|%.3f\n", a->word, b->word,
                    (double)brain->assoc->items[i].strength);
        }
    }
    if (fclose(f) != 0) {
        snprintf(ctx->motivo, sizeof ctx->motivo,
                 "falha ao fechar o estado em \"%.80s\"", caminho_tmp);
        return 0;
    }
    if (rename(caminho_tmp, caminho) != 0) {
        remove(caminho_tmp);
        snprintf(ctx->motivo, sizeof ctx->motivo,
                 "falha ao salvar o estado em \"%.80s\"", caminho);
        return 0;
    }
    return 1;
}

/* Carrega o estado de um treino (cabecalho + tabela de fatos).
 * As linhas bigrama|/assoc| sao aplicadas depois, por
 * treino_restaurar_pares (precisam do lexico ja carregado).
 * Devolve 1 se o estado e valido. */
static int treino_carregar_estado(TreinoCtx *ctx, const char *caminho)
{
    TrainStats *st = ctx->stats;
    FILE *f = NULL;
    char linha[2048];
    int arquivo_invalido = 0;

    train_stats_init(st);
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0;
    }
    ctx->arquivo[0] = '\0';
    while (fgets(linha, (int)sizeof linha, f) != NULL) {
        unsigned int u = 0;
        double d = 0.0;
        int v = 0;
        int i = 0;

        linha[strcspn(linha, "\r\n")] = '\0';
        if (linha[0] == '\0' || linha[0] == '#') {
            continue;
        }
        if (strncmp(linha, "arquivo=", 8) == 0) {
            size_t tamanho = strlen(linha + 8);

            if (tamanho >= sizeof ctx->arquivo) {
                ctx->arquivo[0] = '\0';
                arquivo_invalido = 1;
            } else {
                memcpy(ctx->arquivo, linha + 8, tamanho + 1);
            }
            continue;
        }
        if (strncmp(linha, "motivo=", 7) == 0) {
            snprintf(st->motivo, sizeof st->motivo, "%.127s", linha + 7);
            continue;
        }
        if (strncmp(linha, "fato|", 5) == 0) {
            char *campos[6];
            AutoFato fato;

            if (dividir_campos(linha, campos, 6) == 6) {
                FatoTreino *novo = NULL;

                if (ctx->n_fatos >= TRAIN_MAX_FATOS_REPETIDOS) {
                    continue;
                }
                if (ctx->n_fatos >= ctx->cap_fatos) {
                    unsigned int nova =
                        ctx->cap_fatos == 0 ? 64 : ctx->cap_fatos * 2;
                    FatoTreino *realocado = realloc(
                        ctx->fatos, nova * sizeof(FatoTreino));

                    if (realocado == NULL) {
                        continue;
                    }
                    ctx->fatos = realocado;
                    ctx->cap_fatos = nova;
                }
                snprintf(fato.subject, sizeof fato.subject, "%s",
                         campos[1]);
                snprintf(fato.relation, sizeof fato.relation, "%s",
                         campos[2]);
                snprintf(fato.object, sizeof fato.object, "%s",
                         campos[3]);
                novo = &ctx->fatos[ctx->n_fatos];
                snprintf(novo->subject, sizeof novo->subject, "%.63s",
                         fato.subject);
                snprintf(novo->relation, sizeof novo->relation, "%.31s",
                         fato.relation);
                snprintf(novo->object, sizeof novo->object, "%.63s",
                         fato.object);
                novo->vezes = (unsigned int)atoi(campos[4]);
                novo->vezes_reforcadas = (unsigned int)atoi(campos[5]);
                ctx->n_fatos++;
            }
            continue;
        }
        if (sscanf(linha, "epocas_total=%u", &u) == 1) {
            st->epocas_total = u;
        } else if (sscanf(linha, "epoca_atual=%u", &u) == 1) {
            st->epoca_atual = u;
        } else if (sscanf(linha, "frase_idx=%u", &u) == 1) {
            st->frase_idx = u;
        } else if (sscanf(linha, "frases_por_epoca=%u", &u) == 1) {
            st->frases_por_epoca = u;
        } else if (sscanf(linha, "frases_por_etapa=%u", &u) == 1) {
            st->frases_por_etapa = u;
        } else if (sscanf(linha, "frases_na_etapa=%u", &u) == 1) {
            ctx->frases_na_etapa = u;
        } else if (sscanf(linha, "etapas_feitas=%u", &u) == 1) {
            st->etapas_feitas = u;
        } else if (sscanf(linha, "frases_processadas=%u", &u) == 1) {
            st->frases_processadas = u;
        } else if (sscanf(linha, "palavras_novas=%u", &u) == 1) {
            st->palavras_novas = u;
        } else if (sscanf(linha, "fatos_novos=%u", &u) == 1) {
            st->fatos_novos = u;
        } else if (sscanf(linha, "fatos_consolidados=%u", &u) == 1) {
            st->fatos_consolidados = u;
        } else if (sscanf(linha, "associacoes_novas=%u", &u) == 1) {
            st->associacoes_novas = u;
        } else if (sscanf(linha, "associacoes_reforcadas=%u", &u) == 1) {
            st->associacoes_reforcadas = u;
        } else if (sscanf(linha, "fatos_fracos=%u", &u) == 1) {
            st->fatos_fracos = u;
        } else if (sscanf(linha, "fatos_fortes=%u", &u) == 1) {
            st->fatos_fortes = u;
        } else if (sscanf(linha, "confianca_media=%lf", &d) == 1) {
            st->confianca_media_fatos = d;
        } else if (sscanf(linha, "confianca_base=%lf", &d) == 1) {
            st->confianca_base = d;
        } else if (sscanf(linha, "acerto_base=%lf", &d) == 1) {
            st->acerto_base = d;
        } else if (sscanf(linha, "acerto_final=%lf", &d) == 1) {
            st->acerto_final = d;
        } else if (sscanf(linha, "energia_inicio=%lf", &d) == 1) {
            st->energia_inicio = d;
        } else if (sscanf(linha, "energia_fim=%lf", &d) == 1) {
            st->energia_fim = d;
        } else if (sscanf(linha, "concluido=%d", &v) == 1) {
            st->concluido = v;
        } else if (sscanf(linha, "parou_por_limite=%d", &v) == 1) {
            st->parou_por_limite = v;
        } else if (sscanf(linha, "parou_por_etapas=%d", &v) == 1) {
            st->parou_por_etapas = v;
        } else if (sscanf(linha, "palavras_no_inicio=%u", &u) == 1) {
            st->palavras_no_inicio = u;
        } else if (sscanf(linha, "fatos_no_inicio=%u", &u) == 1) {
            st->fatos_no_inicio = u;
        } else {
            for (i = 1; i <= TRAIN_MAX_EPOCAS_MEDIDAS; i++) {
                char chave[32];

                snprintf(chave, sizeof chave, "acerto_epoca_%d=%%lf", i);
                if (sscanf(linha, chave, &d) == 1) {
                    st->acertos_epoca[i - 1] = d;
                    if ((unsigned int)i > st->n_acertos) {
                        st->n_acertos = (unsigned int)i;
                    }
                    break;
                }
                snprintf(chave, sizeof chave, "confianca_epoca_%d=%%lf",
                         i);
                if (sscanf(linha, chave, &d) == 1) {
                    st->confianca_epoca[i - 1] = d;
                    break;
                }
            }
        }
    }
    fclose(f);
    if (arquivo_invalido || ctx->arquivo[0] == '\0' ||
        st->epocas_total == 0 ||
        st->frases_por_epoca == 0 || st->frases_por_etapa == 0 ||
        st->epoca_atual == 0) {
        return 0;
    }
    snprintf(st->arquivo, sizeof st->arquivo, "%.1023s",
             ctx->arquivo);
    return 1;
}

/* Restaura os pares autorregressivos e as associacoes salvos no
 * estado (o checkpoint nao os guarda). Precisa do lexico ja
 * carregado. Nunca diminui contagens/forcas ja maiores. */
static void treino_restaurar_pares(TreinoCtx *ctx, const char *caminho)
{
    Brain *brain = ctx->brain;
    FILE *f = NULL;
    char linha[1024];

    f = fopen(caminho, "r");
    if (f == NULL) {
        return;
    }
    while (fgets(linha, (int)sizeof linha, f) != NULL) {
        linha[strcspn(linha, "\r\n")] = '\0';
        if (strncmp(linha, "bigrama|", 8) == 0) {
            char *campos[4];

            if (dividir_campos(linha, campos, 4) == 4) {
                autoreg_restore_pair(brain->autoreg, campos[1], campos[2],
                                     (unsigned long)atol(campos[3]));
            }
        } else if (strncmp(linha, "assoc|", 6) == 0) {
            char *campos[4];
            WordEntry *a = NULL;
            WordEntry *b = NULL;

            if (dividir_campos(linha, campos, 4) == 4) {
                a = lexicon_find(brain->lexicon, campos[1]);
                b = lexicon_find(brain->lexicon, campos[2]);
                if (a != NULL && b != NULL) {
                    assoc_restore(brain->assoc, a->id, b->id,
                                  (float)atof(campos[3]));
                }
            }
        }
    }
    fclose(f);
}

/* ---------- Callback de treino (uma frase por vez) ---------- */

/* Processa uma frase valida do corpus. Devolve 1 para continuar ou
 * 0 para parar (limite, etapas ou falha ao salvar). */
static int treino_frase_cb(const char *frase, void *ctx_raw)
{
    TreinoCtx *ctx = (TreinoCtx *)ctx_raw;
    TrainStats *st = ctx->stats;
    Brain *brain = ctx->brain;

    ctx->visitadas++;
    if (ctx->visitadas <= ctx->skip) {
        return 1; /* retomada: pula o que ja foi treinado */
    }
    if (ctx->parar) {
        return 0;
    }
    /* Limites de seguranca antes de cada frase. */
    if (!auto_limites_ok(brain, ctx->motivo, sizeof ctx->motivo)) {
        ctx->parar = 1;
        ctx->parou_limite = 1;
        return 0;
    }
    if (brain->metabolism != NULL &&
        brain->metabolism->energy < TREINO_ENERGIA_MINIMA) {
        snprintf(ctx->motivo, sizeof ctx->motivo,
                 "energia baixa (%.2f) — converse um pouco para recuperar "
                 "e retome depois",
                 (double)brain->metabolism->energy);
        ctx->parar = 1;
        ctx->parou_limite = 1;
        return 0;
    }
    if (ctx->epoca_eh_primeira) {
        treinar_frase_nova(ctx, frase);
    } else {
        treinar_frase_reforco(ctx, frase);
    }
    st->frases_processadas++;
    st->frase_idx++;
    ctx->frases_na_etapa++;
    /* Lote: tick (consolidacao/esquecimento) + plasticidade Hebbiana
     * na rede de aprendizado + gasto de energia. */
    if (st->frases_processadas % TRAIN_LOTE_FRASES == 0) {
        brain_tick(brain);
        brain_plasticidade(brain, TREINO_TAXA_PLASTICIDADE);
        if (brain->metabolism != NULL) {
            metabolism_spend(brain->metabolism,
                             TREINO_GASTO_ENERGIA_LOTE);
        }
    }
    /* Etapa: salva checkpoint + estado para poder parar e retomar. */
    if (ctx->frases_na_etapa >= st->frases_por_etapa) {
        if (!treino_salvar_estado(ctx)) {
            ctx->parar = 1;
            ctx->falhou_salvar = 1;
            return 0;
        }
        ctx->frases_na_etapa = 0;
        ctx->etapas_nesta_invocacao++;
        st->etapas_feitas++;
        printf("[treino] etapa %u: epoca %u/%u, %u/%u frases desta "
               "epoca, %u frases no total.\n",
               st->etapas_feitas, st->epoca_atual, st->epocas_total,
               st->frase_idx, st->frases_por_epoca,
               st->frases_processadas);
        fflush(stdout);
        if (ctx->max_etapas > 0 &&
            ctx->etapas_nesta_invocacao >= ctx->max_etapas) {
            ctx->parar = 1;
            ctx->parou_etapas = 1;
            return 0;
        }
    }
    return 1;
}

/* Callback da pre-varredura: so conta as frases validas. */
static int contar_frases_cb(const char *frase, void *ctx_raw)
{
    unsigned int *n = (unsigned int *)ctx_raw;

    (void)frase;
    (*n)++;
    return 1;
}

/* ---------- Loop principal do treino ---------- */

/* Continua o treino do ponto salvo em ctx (epoca_atual/frase_idx).
 * Devolve 1 se terminou ou pausou de forma controlada, 0 se falhou
 * ao salvar. */
static int treino_continuar(TreinoCtx *ctx)
{
    TrainStats *st = ctx->stats;
    Brain *brain = ctx->brain;

    snprintf(st->arquivo, sizeof st->arquivo, "%.1023s",
             ctx->arquivo);
    while (st->epoca_atual <= st->epocas_total) {
        unsigned int epoca = st->epoca_atual;
        unsigned int consolidados_antes = 0;
        double acerto = -1.0;

        ctx->visitadas = 0;
        ctx->skip = st->frase_idx;
        ctx->epoca_eh_primeira = (epoca == 1);
        ctx->parar = 0;
        printf("[treino] Epoca %u/%u: lendo \"%s\"...\n", epoca,
               st->epocas_total, ctx->arquivo);
        fflush(stdout);
        auto_percorrer_frases_arquivo(ctx->arquivo, treino_frase_cb, ctx);
        if (ctx->parar) {
            break; /* limite, etapas ou falha ao salvar */
        }
        /* Fim da epoca: consolidacao + medida de progresso. */
        consolidados_antes = st->fatos_consolidados;
        st->fatos_consolidados += treino_fim_epoca(ctx);
        acerto = train_avaliar(brain, ctx->arquivo,
                               TRAIN_AMOSTRA_AVALIACAO);
        if (acerto >= 0.0 && st->n_acertos < TRAIN_MAX_EPOCAS_MEDIDAS) {
            st->acertos_epoca[st->n_acertos] = acerto;
            st->confianca_epoca[st->n_acertos] =
                st->confianca_media_fatos;
            st->n_acertos++;
        }
        printf("[treino] Epoca %u concluida: previsao %.0f%%, "
               "confianca media dos fatos %.2f, %u fatos consolidados.\n",
               epoca, acerto < 0.0 ? 0.0 : acerto * 100.0,
               st->confianca_media_fatos,
               st->fatos_consolidados - consolidados_antes);
        fflush(stdout);
        /* Avanca ANTES de salvar: o estado guardado ja e o da
         * proxima epoca (retomar nao repete a epoca concluida). */
        st->epoca_atual++;
        st->frase_idx = 0;
        if (!treino_salvar_estado(ctx)) {
            ctx->falhou_salvar = 1;
            break;
        }
    }
    /* Sincroniza flags e motivo para o relatorio. */
    st->parou_por_limite = ctx->parou_limite;
    st->parou_por_etapas = ctx->parou_etapas;
    if (ctx->motivo[0] != '\0') {
        snprintf(st->motivo, sizeof st->motivo, "%s", ctx->motivo);
    }
    if (ctx->falhou_salvar) {
        return 0;
    }
    if (st->epoca_atual > st->epocas_total) {
        st->concluido = 1;
        st->acerto_final = st->n_acertos > 0
                               ? st->acertos_epoca[st->n_acertos - 1]
                               : st->acerto_base;
        if (!treino_salvar_estado(ctx)) {
            return 0;
        }
        return 1;
    }
    /* Pausado no meio: salva o estado atual para retomar depois. */
    if (!treino_salvar_estado(ctx)) {
        return 0;
    }
    return 1;
}

/* ---------- API publica ---------- */

int train_treinar(Brain *brain, const char *arquivo, unsigned int epocas,
                  unsigned int frases_por_etapa, const char *dir_treino,
                  unsigned int max_etapas, TrainStats *stats)
{
    TrainStats local;
    TreinoCtx ctx;
    char dir[1024];
    char estado_caminho[1200];
    FILE *f = NULL;
    int tem_estado = 0;
    int ok = 0;

    if (brain == NULL || arquivo == NULL || arquivo[0] == '\0') {
        return 0;
    }
    if (stats == NULL) {
        train_stats_init(&local);
        stats = &local;
    }
    if (strlen(arquivo) >= sizeof ctx.arquivo) {
        train_stats_init(stats);
        snprintf(stats->motivo, sizeof stats->motivo,
                 "o caminho do corpus excede o limite de %zu bytes",
                 sizeof ctx.arquivo - 1);
        return 0;
    }
    if (dir_treino != NULL && dir_treino[0] != '\0' &&
        strlen(dir_treino) >= sizeof dir) {
        train_stats_init(stats);
        snprintf(stats->motivo, sizeof stats->motivo,
                 "o caminho do diretório de treino excede 1023 bytes");
        return 0;
    }
    if (epocas == 0) {
        epocas = TRAIN_EPOCAS_PADRAO;
    }
    if (epocas > TRAIN_MAX_EPOCAS_MEDIDAS) {
        epocas = TRAIN_MAX_EPOCAS_MEDIDAS;
    }
    if (frases_por_etapa == 0) {
        frases_por_etapa = TRAIN_FRASES_POR_ETAPA_PADRAO;
    }
    if (dir_treino != NULL && dir_treino[0] != '\0') {
        snprintf(dir, sizeof dir, "%s", dir_treino);
    } else {
        train_dir_padrao(arquivo, dir, sizeof dir);
    }
    memset(&ctx, 0, sizeof ctx);
    ctx.brain = brain;
    ctx.stats = stats;
    ctx.max_etapas = max_etapas;
    snprintf(ctx.arquivo, sizeof ctx.arquivo, "%s", arquivo);
    snprintf(ctx.dir, sizeof ctx.dir, "%s", dir);
    snprintf(ctx.dir_checkpoint, sizeof ctx.dir_checkpoint, "%s/checkpoint",
             dir);
    snprintf(estado_caminho, sizeof estado_caminho, "%s/estado.txt", dir);
    f = fopen(estado_caminho, "r");
    tem_estado = (f != NULL);
    if (f != NULL) {
        fclose(f);
    }

    if (tem_estado) {
        /* Retoma o treino salvo (mesmo arquivo, mesmos parametros). */
        if (!treino_carregar_estado(&ctx, estado_caminho)) {
            snprintf(stats->motivo, sizeof stats->motivo,
                     "estado de treino invalido em \"%.80s\"", dir);
            free(ctx.fatos);
            return 0;
        }
        if (strcmp(ctx.arquivo, arquivo) != 0) {
            snprintf(stats->motivo, sizeof stats->motivo,
                     "o diretorio \"%.20s\" ja tem treino de outro arquivo "
                     "(\"%.20s\"); use outro diretorio ou apague-o",
                     dir, ctx.arquivo);
            free(ctx.fatos);
            return 0;
        }
        if (stats->concluido) {
            printf("[treino] O treino de \"%s\" ja esta concluido "
                   "(%u epocas). Para treinar de novo, apague \"%s\".\n",
                   arquivo, stats->epocas_total, dir);
            fflush(stdout);
            free(ctx.fatos);
            return 1;
        }
        if (!brain_load(brain, ctx.dir_checkpoint)) {
            snprintf(stats->motivo, sizeof stats->motivo,
                     "nao consegui carregar o checkpoint em \"%.80s\"",
                     ctx.dir_checkpoint);
            free(ctx.fatos);
            return 0;
        }
        treino_restaurar_pares(&ctx, estado_caminho);
        printf("[treino] Retomando \"%s\": epoca %u/%u, frase %u/%u.\n",
               arquivo, stats->epoca_atual, stats->epocas_total,
               stats->frase_idx, stats->frases_por_epoca);
        fflush(stdout);
    } else {
        /* Treino novo: pre-varredura, linha de base e estado inicial. */
        unsigned int n_frases = 0;

        auto_percorrer_frases_arquivo(arquivo, contar_frases_cb,
                                      &n_frases);
        if (n_frases == 0) {
            snprintf(stats->motivo, sizeof stats->motivo,
                     "nenhuma frase valida em \"%s\"", arquivo);
            return 0;
        }
        train_stats_init(stats);
        stats->epocas_total = epocas;
        stats->epoca_atual = 1;
        stats->frase_idx = 0;
        stats->frases_por_epoca = n_frases;
        stats->frases_por_etapa = frases_por_etapa;
        stats->palavras_no_inicio = lexicon_count(brain->lexicon);
        stats->fatos_no_inicio = semmem_count(brain->semmem);
        stats->energia_inicio = brain->metabolism != NULL
                                    ? (double)brain->metabolism->energy
                                    : 1.0;
        stats->energia_fim = stats->energia_inicio;
        treino_atualizar_bandos(&ctx);
        stats->confianca_base = stats->confianca_media_fatos;
        stats->acerto_base = train_avaliar(brain, arquivo,
                                           TRAIN_AMOSTRA_AVALIACAO);
        printf("[treino] Treinando \"%s\": %u frases por epoca, %u "
               "epocas, etapas de %u frases. Previsao antes do treino: "
               "%.0f%%.\n",
               arquivo, n_frases, epocas, frases_por_etapa,
               stats->acerto_base < 0.0 ? 0.0
                                        : stats->acerto_base * 100.0);
        fflush(stdout);
        if (!treino_salvar_estado(&ctx)) {
            snprintf(stats->motivo, sizeof stats->motivo, "%.127s",
                     ctx.motivo);
            free(ctx.fatos);
            return 0;
        }
    }
    ok = treino_continuar(&ctx);
    free(ctx.fatos);
    return ok;
}

int train_retomar(Brain *brain, const char *dir_treino,
                  unsigned int max_etapas, TrainStats *stats)
{
    TrainStats local;
    TreinoCtx ctx;
    char estado_caminho[1200];
    int ok = 0;

    if (brain == NULL || dir_treino == NULL || dir_treino[0] == '\0') {
        return 0;
    }
    if (stats == NULL) {
        train_stats_init(&local);
        stats = &local;
    }
    if (strlen(dir_treino) >= sizeof ctx.dir) {
        train_stats_init(stats);
        snprintf(stats->motivo, sizeof stats->motivo,
                 "o caminho do diretório de treino excede 1023 bytes");
        return 0;
    }
    memset(&ctx, 0, sizeof ctx);
    ctx.brain = brain;
    ctx.stats = stats;
    ctx.max_etapas = max_etapas;
    snprintf(ctx.dir, sizeof ctx.dir, "%s", dir_treino);
    snprintf(ctx.dir_checkpoint, sizeof ctx.dir_checkpoint,
             "%s/checkpoint", dir_treino);
    snprintf(estado_caminho, sizeof estado_caminho, "%s/estado.txt",
             dir_treino);
    if (!treino_carregar_estado(&ctx, estado_caminho)) {
        snprintf(stats->motivo, sizeof stats->motivo,
                 "nao ha estado de treino valido em \"%.80s\"", dir_treino);
        free(ctx.fatos);
        return 0;
    }
    if (stats->concluido) {
        printf("[treino] O treino de \"%s\" ja esta concluido "
               "(%u epocas).\n",
               ctx.arquivo, stats->epocas_total);
        fflush(stdout);
        free(ctx.fatos);
        return 1;
    }
    if (!brain_load(brain, ctx.dir_checkpoint)) {
        snprintf(stats->motivo, sizeof stats->motivo,
                 "nao consegui carregar o checkpoint em \"%.80s\"",
                 ctx.dir_checkpoint);
        free(ctx.fatos);
        return 0;
    }
    treino_restaurar_pares(&ctx, estado_caminho);
    printf("[treino] Retomando \"%s\": epoca %u/%u, frase %u/%u.\n",
           ctx.arquivo, stats->epoca_atual, stats->epocas_total,
           stats->frase_idx, stats->frases_por_epoca);
    fflush(stdout);
    ok = treino_continuar(&ctx);
    free(ctx.fatos);
    return ok;
}

void train_mostrar_relatorio(const TrainStats *stats, const char *arquivo)
{
    unsigned int i = 0;

    if (stats == NULL) {
        return;
    }
    printf("[treino] Relatorio — %s\n",
           arquivo != NULL ? arquivo
                           : (stats->arquivo[0] != '\0' ? stats->arquivo
                                                        : "(sem arquivo)"));
    printf("  epocas: %u de %u%s\n", stats->epoca_atual > stats->epocas_total
                                         ? stats->epocas_total
                                         : stats->epoca_atual,
           stats->epocas_total,
           stats->concluido ? " (concluido)" : " (incompleto)");
    printf("  frases processadas: %u (%u por epoca)\n",
           stats->frases_processadas, stats->frases_por_epoca);
    printf("  etapas salvas: %u (de %u frases cada)\n",
           stats->etapas_feitas, stats->frases_por_etapa);
    printf("  palavras novas: %u\n", stats->palavras_novas);
    printf("  fatos novos: %u (fracos: %u, fortes: %u)\n",
           stats->fatos_novos, stats->fatos_fracos, stats->fatos_fortes);
    printf("  fatos consolidados: %u\n", stats->fatos_consolidados);
    printf("  associacoes: %u novas, %u reforcadas\n",
           stats->associacoes_novas, stats->associacoes_reforcadas);
    printf("  previsao da proxima palavra: base %.0f%%",
           stats->acerto_base < 0.0 ? 0.0 : stats->acerto_base * 100.0);
    for (i = 0; i < stats->n_acertos; i++) {
        printf(" -> epoca %u: %.0f%%", i + 1,
               stats->acertos_epoca[i] * 100.0);
    }
    printf("\n");
    printf("  confianca media dos fatos: base %.2f",
           stats->confianca_base);
    for (i = 0; i < stats->n_acertos; i++) {
        printf(" -> epoca %u: %.2f", i + 1, stats->confianca_epoca[i]);
    }
    printf("\n");
    printf("  energia: %.2f -> %.2f\n", stats->energia_inicio,
           stats->energia_fim);
    if (stats->concluido) {
        printf("  estado: concluido.\n");
    } else if (stats->parou_por_limite) {
        printf("  estado: pausado por limite de seguranca: %s\n",
               stats->motivo);
    } else if (stats->parou_por_etapas) {
        printf("  estado: pausado apos %u etapas. Use /retomar para "
               "continuar.\n",
               stats->etapas_feitas);
    } else {
        printf("  estado: pausado na epoca %u, frase %u/%u.\n",
               stats->epoca_atual, stats->frase_idx,
               stats->frases_por_epoca);
    }
    fflush(stdout);
}
