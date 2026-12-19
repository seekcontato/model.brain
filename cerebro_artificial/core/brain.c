/* brain.c - O cerebro artificial integrado (Etapa 10).
 * Cria e coordena todas as regioes, redes e subsistemas, e expoe o
 * ciclo de vida: criar, tick, aprender, responder, salvar e carregar.
 * Em pt-BR. */
#include "core/brain.h"

#include "communication/dialogue.h"
#include "communication/dialogue_dataset.h"
#include "learning/autonomous_learning.h"
#include "learning/plasticity.h"
#include "memory/consolidation.h"
#include "memory/forgetting.h"
#include "storage/checkpoint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Ids das redes (unicos por regiao) e quantidade de neuronios iniciais. */
#define REDE_RACIOCINIO    1
#define REDE_PLANEJAMENTO  2
#define REDE_INTENCAO      3
#define REDE_CARACTERES    4
#define REDE_LEXICAL       5
#define REDE_SEMANTICA     6
#define REDE_MEMORIA       7
#define REDE_EPISODICA     8
#define REDE_APRENDIZADO   9
#define REDE_PLASTICIDADE  10

#define REDE_CAPACIDADE    32
#define REDE_N_NEURONIOS   32

static int verificar_crescimento_aprendizado(void *context,
                                             unsigned int novos_neuronios,
                                             unsigned int novas_sinapses,
                                             unsigned int novos_bindings)
{
    Brain *brain = (Brain *)context;

    return auto_limites_crescimento_ok_locked(brain, novos_neuronios,
                                              novas_sinapses,
                                              novos_bindings, NULL, 0);
}

/* Cria uma rede ja povoada com neuronios encadeados por sinapses. */
static NeuralNetwork *criar_rede_povoada(unsigned int id, const char *nome,
                                         int especializacao)
{
    NeuralNetwork *net = NULL;
    unsigned int i = 0;
    unsigned long ids[REDE_N_NEURONIOS];

    net = network_create(id, nome, REDE_CAPACIDADE);
    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < REDE_N_NEURONIOS; i++) {
        ids[i] = network_add_neuron(net, especializacao);
        if (ids[i] == 0) {
            network_destroy(net);
            return NULL;
        }
    }
    /* Encadeia os neuronios: cada um alimenta o proximo. */
    for (i = 0; i + 1 < REDE_N_NEURONIOS; i++) {
        network_add_synapse(net, ids[i], ids[i + 1], 0.5f);
    }
    return net;
}

/* Adiciona uma rede a regiao; destroi a rede e devolve 0 se falhar. */
static int ligar_rede(NeuralRegion *reg, NeuralNetwork *net)
{
    if (reg == NULL || net == NULL) {
        network_destroy(net);
        return 0;
    }
    if (!region_add_network(reg, net)) {
        network_destroy(net);
        return 0;
    }
    return 1;
}

/* Destroi as redes de uma regiao e depois a propria regiao.
 * (region_destroy nao destroi as redes; isso e feito aqui.) */
static void destruir_regiao_completa(NeuralRegion *reg)
{
    unsigned int i = 0;

    if (reg == NULL) {
        return;
    }
    for (i = 0; i < reg->network_count; i++) {
        network_destroy(reg->networks[i]);
    }
    region_destroy(reg);
}

Brain *brain_create(const char *name)
{
    Brain *brain = NULL;
    NeuralNetwork *aprendizado = NULL;

    brain = calloc(1, sizeof *brain);
    if (brain == NULL) {
        return NULL;
    }
    if (name != NULL) {
        strncpy(brain->name, name, sizeof brain->name - 1);
    } else {
        strncpy(brain->name, "Cérebro Neural", sizeof brain->name - 1);
    }
    brain->name[sizeof brain->name - 1] = '\0';
    brain->tick = 0;
    brain->next_neuron_id = 1;
    brain->cognitive_state.complexity = 0.0f;
    brain->cognitive_state.uncertainty = 1.0f;
    brain->cognitive_state.reasoning_depth = 1;
    brain->cognitive_state.internal_thought_active = 0;
    brain->cognitive_state.verbal_thought_active = 0;
    if (pthread_mutex_init(&brain->lock, NULL) != 0) {
        free(brain);
        return NULL;
    }

    /* Regiao cognitiva: raciocinio, planejamento, intencao. */
    brain->cognitive = region_create(1, "cognitiva");
    brain->linguistic = region_create(2, "linguística");
    brain->memory_region = region_create(3, "memória");
    brain->adaptive = region_create(4, "adaptativa");
    if (brain->cognitive == NULL || brain->linguistic == NULL ||
        brain->memory_region == NULL || brain->adaptive == NULL) {
        goto falhou;
    }
    if (!ligar_rede(brain->cognitive,
                    criar_rede_povoada(REDE_RACIOCINIO, "raciocínio",
                                       SPEC_RACIOCINIO)) ||
        !ligar_rede(brain->cognitive,
                    criar_rede_povoada(REDE_PLANEJAMENTO, "planejamento",
                                       SPEC_RACIOCINIO)) ||
        !ligar_rede(brain->cognitive,
                    criar_rede_povoada(REDE_INTENCAO, "intenção",
                                       SPEC_RACIOCINIO)) ||
        !ligar_rede(brain->linguistic,
                    criar_rede_povoada(REDE_CARACTERES, "caracteres",
                                       SPEC_CARACTERE)) ||
        !ligar_rede(brain->linguistic,
                    criar_rede_povoada(REDE_LEXICAL, "lexical",
                                       SPEC_LEXICAL)) ||
        !ligar_rede(brain->linguistic,
                    criar_rede_povoada(REDE_SEMANTICA, "semântica",
                                       SPEC_SEMANTICO)) ||
        !ligar_rede(brain->memory_region,
                    criar_rede_povoada(REDE_MEMORIA, "memória",
                                       SPEC_MEMORIA)) ||
        !ligar_rede(brain->memory_region,
                    criar_rede_povoada(REDE_EPISODICA, "episódica",
                                       SPEC_MEMORIA)) ||
        !ligar_rede(brain->adaptive,
                    criar_rede_povoada(REDE_APRENDIZADO, "aprendizado",
                                       SPEC_GERAL)) ||
        !ligar_rede(brain->adaptive,
                    criar_rede_povoada(REDE_PLASTICIDADE, "plasticidade",
                                       SPEC_GERAL))) {
        goto falhou;
    }

    brain->scheduler = scheduler_create(64);
    if (brain->scheduler == NULL) {
        goto falhou;
    }

    /* Linguagem. */
    brain->chars = charnet_create();
    brain->lexicon = lexicon_create();
    brain->semnet = semnet_create();
    if (brain->chars == NULL || brain->lexicon == NULL ||
        brain->semnet == NULL) {
        goto falhou;
    }
    brain->wordgen = wordgen_create(brain->lexicon);
    brain->autoreg = autoreg_create(brain->lexicon);
    if (brain->wordgen == NULL || brain->autoreg == NULL) {
        goto falhou;
    }
    brain->dialogue_dataset = dialogue_dataset_create();
    if (brain->dialogue_dataset == NULL) {
        goto falhou;
    }

    /* Memoria. */
    brain->distmem = distmem_create();
    brain->episodic = episodic_create();
    brain->semmem = semmem_create();
    brain->assoc = assoc_create();
    if (brain->distmem == NULL || brain->episodic == NULL ||
        brain->semmem == NULL || brain->assoc == NULL) {
        goto falhou;
    }

    /* Cognicao. */
    brain->verbal = verbal_create();
    brain->internal = internal_create();
    brain->intentions = intention_manager_create(5);
    brain->gaps = gaps_create();
    if (brain->verbal == NULL || brain->internal == NULL ||
        brain->intentions == NULL || brain->gaps == NULL) {
        goto falhou;
    }

    /* Aprendizado e metabolismo. */
    aprendizado = region_find_network(brain->adaptive, REDE_APRENDIZADO);
    brain->learning = learning_engine_create_with_lock(aprendizado,
                                                       &brain->lock);
    brain->metabolism = metabolism_create(100.0f, 100);
    brain->experiences = experience_log_create();
    if (brain->learning == NULL || brain->metabolism == NULL ||
        brain->experiences == NULL) {
        goto falhou;
    }

    /* Seguranca. */
    brain->permissions = permissions_default();
    brain->limits = limits_default();
    learning_engine_set_growth_guard(brain->learning,
                                     verificar_crescimento_aprendizado,
                                     brain);
    if (!learning_engine_start(brain->learning)) {
        goto falhou;
    }
    return brain;

falhou:
    brain_destroy(brain);
    return NULL;
}

void brain_destroy(Brain *brain)
{
    if (brain == NULL) {
        return;
    }
    /* Ordem inversa da criacao. O motor de aprendizado e parado antes
     * de qualquer rede ser destruida (ele aponta para a rede de
     * aprendizado da regiao adaptativa). */
    if (brain->learning != NULL) {
        learning_engine_destroy(brain->learning);
        brain->learning = NULL;
    }
    if (brain->metabolism != NULL) {
        metabolism_destroy(brain->metabolism);
        brain->metabolism = NULL;
    }
    if (brain->experiences != NULL) {
        experience_log_destroy(brain->experiences);
        brain->experiences = NULL;
    }
    if (brain->intentions != NULL) {
        intention_manager_destroy(brain->intentions);
        brain->intentions = NULL;
    }
    if (brain->gaps != NULL) {
        gaps_destroy(brain->gaps);
        brain->gaps = NULL;
    }
    if (brain->internal != NULL) {
        internal_destroy(brain->internal);
        brain->internal = NULL;
    }
    if (brain->verbal != NULL) {
        verbal_destroy(brain->verbal);
        brain->verbal = NULL;
    }
    if (brain->assoc != NULL) {
        assoc_destroy(brain->assoc);
        brain->assoc = NULL;
    }
    if (brain->semmem != NULL) {
        semmem_destroy(brain->semmem);
        brain->semmem = NULL;
    }
    if (brain->episodic != NULL) {
        episodic_destroy(brain->episodic);
        brain->episodic = NULL;
    }
    if (brain->distmem != NULL) {
        distmem_destroy(brain->distmem);
        brain->distmem = NULL;
    }
    if (brain->autoreg != NULL) {
        autoreg_destroy(brain->autoreg);
        brain->autoreg = NULL;
    }
    if (brain->dialogue_dataset != NULL) {
        dialogue_dataset_destroy(brain->dialogue_dataset);
        brain->dialogue_dataset = NULL;
    }
    if (brain->wordgen != NULL) {
        wordgen_destroy(brain->wordgen);
        brain->wordgen = NULL;
    }
    if (brain->semnet != NULL) {
        semnet_destroy(brain->semnet);
        brain->semnet = NULL;
    }
    if (brain->lexicon != NULL) {
        lexicon_destroy(brain->lexicon);
        brain->lexicon = NULL;
    }
    if (brain->chars != NULL) {
        charnet_destroy(brain->chars);
        brain->chars = NULL;
    }
    if (brain->scheduler != NULL) {
        scheduler_destroy(brain->scheduler);
        brain->scheduler = NULL;
    }
    destruir_regiao_completa(brain->adaptive);
    destruir_regiao_completa(brain->memory_region);
    destruir_regiao_completa(brain->linguistic);
    destruir_regiao_completa(brain->cognitive);
    brain->adaptive = NULL;
    brain->memory_region = NULL;
    brain->linguistic = NULL;
    brain->cognitive = NULL;
    pthread_mutex_destroy(&brain->lock);
    free(brain);
}

/* Um ciclo do cerebro: envelhece neuronios, propaga as regioes,
 * consolida quando for a hora. */
void brain_tick(Brain *brain)
{
    NeuralRegion *regioes[4];
    int r = 0;
    unsigned int i = 0;
    unsigned int j = 0;

    if (brain == NULL) {
        return;
    }
    pthread_mutex_lock(&brain->lock);
    brain->tick++;
    regioes[0] = brain->cognitive;
    regioes[1] = brain->linguistic;
    regioes[2] = brain->memory_region;
    regioes[3] = brain->adaptive;
    for (r = 0; r < 4; r++) {
        NeuralRegion *reg = regioes[r];

        if (reg == NULL) {
            continue;
        }
        for (i = 0; i < reg->network_count; i++) {
            NeuralNetwork *net = reg->networks[i];

            if (net == NULL) {
                continue;
            }
            for (j = 0; j < net->neuron_count; j++) {
                neuron_age_tick(&net->neurons[j]);
            }
            network_propagate(net);
        }
    }
    if (brain->intentions != NULL) {
        intention_tick(brain->intentions);
    }
    /* A cada 10 ticks: consolidacao e esquecimento. */
    if (brain->tick % 10 == 0) {
        consolidation_run(brain->distmem, brain->episodic, brain->semmem,
                          brain->tick);
        forgetting_run(brain->distmem, brain->tick, 0.1f);
    }
    pthread_mutex_unlock(&brain->lock);
}

/* 1 se a palavra e um artigo (para o sujeito do fato nao ser "o"/"a"). */
static int eh_artigo(const char *palavra)
{
    static const char *artigos[] = {
        "o", "a", "os", "as", "um", "uma", "uns", "umas", NULL
    };
    int i = 0;

    for (i = 0; artigos[i] != NULL; i++) {
        if (strcmp(palavra, artigos[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Copia src para dst em minusculas (ASCII) e sem pontuacao final. */
static void limpar_palavra(char *dst, size_t dst_size, const char *src)
{
    size_t n = 0;
    size_t i = 0;

    if (dst_size == 0) {
        return;
    }
    for (i = 0; src[i] != '\0' && n + 1 < dst_size; i++) {
        char c = src[i];

        if (c == '.' || c == ',' || c == '!' || c == '?' || c == ';' ||
            c == ':') {
            continue;
        }
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        dst[n++] = c;
    }
    dst[n] = '\0';
}

/* Extrai um fato "X é Y" de uma frase simples. Devolve 1 se achou. */
static int extrair_fato(const char *texto, char *sujeito, size_t sujeito_tam,
                        char *objeto, size_t objeto_tam)
{
    char copia[256];
    char *tokens[32];
    int ntok = 0;
    char *p = NULL;
    int conector = -1;
    int i = 0;
    int inicio_sujeito = 0;

    if (texto == NULL || sujeito == NULL || objeto == NULL ||
        sujeito_tam == 0 || objeto_tam == 0 ||
        auto_frase_contem_negacao(texto)) {
        return 0;
    }
    strncpy(copia, texto, sizeof copia - 1);
    copia[sizeof copia - 1] = '\0';
    p = strtok(copia, " \t\r\n");
    while (p != NULL && ntok < 32) {
        tokens[ntok++] = p;
        p = strtok(NULL, " \t\r\n");
    }
    if (ntok < 3) {
        return 0;
    }
    for (i = 0; i < ntok; i++) {
        char limpo[64];

        limpar_palavra(limpo, sizeof limpo, tokens[i]);
        if (strcmp(limpo, "é") == 0) {
            conector = i;
            break;
        }
    }
    if (conector <= 0 || conector >= ntok - 1) {
        return 0;
    }
    /* Sujeito: primeiro token que nao e artigo. */
    inicio_sujeito = 0;
    {
        char limpo[64];

        limpar_palavra(limpo, sizeof limpo, tokens[0]);
        if (eh_artigo(limpo) && ntok > 1) {
            inicio_sujeito = 1;
        }
    }
    if (inicio_sujeito >= conector) {
        return 0;
    }
    limpar_palavra(sujeito, sujeito_tam, tokens[inicio_sujeito]);
    /* Objeto: TODAS as palavras depois do conector, nao so a
     * ultima. "Funcionar é processar palavras para gerar
     * respostas." tem objeto "processar palavras para gerar
     * respostas" — guardar so "respostas" fazia o cerebro responder
     * "funcionar é respostas." (bug da 1.1.1). */
    objeto[0] = '\0';
    for (i = conector + 1; i < ntok; i++) {
        char limpo[64];

        limpar_palavra(limpo, sizeof limpo, tokens[i]);
        if (limpo[0] == '\0') {
            continue;
        }
        if (objeto[0] != '\0') {
            size_t n = strlen(objeto);

            if (n + 1 < objeto_tam) {
                objeto[n] = ' ';
                objeto[n + 1] = '\0';
            }
        }
        {
            size_t n = strlen(objeto);
            size_t resto = 0;

            if (n + 1 < objeto_tam) {
                resto = objeto_tam - n - 1;
                strncat(objeto, limpo, resto);
            }
        }
    }
    if (sujeito[0] == '\0' || objeto[0] == '\0') {
        return 0;
    }
    return 1;
}

/* Extrai um fato "X é Y" (objeto = frase completa). Versao publica
 * de extrair_fato: o reparo de checkpoints antigos precisa dela
 * para reconstruir o objeto certo a partir do episodio salvo. */
int brain_extrair_fato(const char *texto, char *sujeito,
                       size_t sujeito_tam, char *objeto, size_t objeto_tam)
{
    return extrair_fato(texto, sujeito, sujeito_tam, objeto, objeto_tam);
}

/* Aprende um texto: treina caracteres, lexico, semantica, autorregressao
 * e registra a experiencia. is_fact=1 indica fato confirmado. */
void brain_learn_text(Brain *brain, const char *text, int is_fact)
{
    char episodio[300];
    char sujeito[64];
    char objeto[64];
    AutoFato fatos_extraidos[2];
    int n_fatos_extraidos = 0;
    int tipo = 0;
    float recompensa = 0.0f;
    NeuralNetwork *rede_memoria = NULL;

    if (brain == NULL || text == NULL || text[0] == '\0') {
        return;
    }
    n_fatos_extraidos = auto_extrair_fatos(text, fatos_extraidos, 2);
    learning_engine_transaction_begin(brain->learning);
    pthread_mutex_lock(&brain->lock);
    charnet_train_text(brain->chars, text);
    lexicon_learn_text(brain->lexicon, text);
    semnet_learn_sentence(brain->semnet, text);
    autoreg_train_text(brain->autoreg, text);
    if (extrair_fato(text, sujeito, sizeof sujeito, objeto,
                     sizeof objeto) &&
        !(n_fatos_extraidos > 0 &&
          (fatos_extraidos[0].subject_type != SEMANTIC_ENTITY_UNKNOWN ||
           strcmp(fatos_extraidos[0].relation,
                  SEMANTIC_RELATION_COUNTRY_ALIAS) == 0))) {
        semmem_add_fact(brain->semmem, sujeito, "é", objeto,
                        is_fact ? 0.9f : 0.5f);
    }
    {
        int i;

        for (i = 0; i < n_fatos_extraidos; i++) {
            const char *relation = fatos_extraidos[i].relation;
            int relation_type = 0;
            float confidence = is_fact ? 0.9f : 0.5f;

            if (strcmp(relation, SEMANTIC_RELATION_COUNTRY_ALIAS) == 0) {
                semmem_add_fact(brain->semmem, fatos_extraidos[i].subject,
                                relation, fatos_extraidos[i].object,
                                confidence);
                continue;
            }
            if (fatos_extraidos[i].subject_type !=
                SEMANTIC_ENTITY_UNKNOWN) {
                semmem_add_fact_typed(
                    brain->semmem, fatos_extraidos[i].subject, relation,
                    fatos_extraidos[i].object, confidence,
                    fatos_extraidos[i].subject_type);
            }
            if (strcmp(relation, "são") == 0) {
                relation_type = REL_IS_A;
            } else if (strcmp(relation, "de") == 0 ||
                       strcmp(relation, "faz parte de") == 0) {
                relation_type = REL_PART_OF;
            } else {
                continue;
            }
            semmem_add_fact(brain->semmem, fatos_extraidos[i].subject,
                            relation, fatos_extraidos[i].object, confidence);
            semnet_add_relation(brain->semnet,
                                fatos_extraidos[i].subject,
                                fatos_extraidos[i].object, relation_type,
                                confidence);
        }
    }
    snprintf(episodio, sizeof episodio, "Aprendeu: %.280s", text);
    episodic_add(brain->episodic, episodio, brain->tick,
                 is_fact ? 0.9f : 0.5f);
    tipo = is_fact ? EXP_FACT : EXP_HYPOTHESIS;
    recompensa = is_fact ? 0.9f : 0.0f;
    experience_add(brain->experiences, text, tipo, recompensa, brain->tick);
    learning_submit_experience_in_transaction(brain->learning, text, tipo,
                                              recompensa, brain->tick);
    /* Armazena um padrao distribuido simples na memoria distribuida,
     * usando neuronios da rede de memoria. */
    rede_memoria = region_find_network(brain->memory_region, REDE_MEMORIA);
    if (rede_memoria != NULL && rede_memoria->neuron_count > 0) {
        unsigned long ids[8];
        float pesos[8];
        unsigned int n = rede_memoria->neuron_count < 8u
                             ? rede_memoria->neuron_count
                             : 8u;
        unsigned int i = 0;

        for (i = 0; i < n; i++) {
            ids[i] = rede_memoria->neurons[i].id;
            pesos[i] = 1.0f / (float)n;
        }
        distmem_store(brain->distmem, text, ids, pesos, n,
                      is_fact ? 0.9f : 0.5f);
    }
    wordgen_collect(brain->wordgen);
    pthread_mutex_unlock(&brain->lock);
    learning_engine_transaction_end(brain->learning);
}

/* Responde a uma entrada (ciclo completo de dialogo). Devolve 1 se
 * respondeu, 0 se nao soube. */
int brain_respond(Brain *brain, const char *input, char *out, size_t out_size)
{
    if (brain == NULL || input == NULL || out == NULL || out_size == 0) {
        return 0;
    }
    return dialogue_respond(brain, input, out, out_size);
}

/* Salva/carrega o cerebro inteiro (checkpoints). Devolve 1 se ok. */
int brain_save(Brain *brain, const char *dir)
{
    int ok = 0;
    int restart_learning = 0;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    if (brain->learning != NULL) {
        learning_engine_transaction_begin(brain->learning);
        restart_learning = learning_engine_is_running(brain->learning);
        learning_engine_stop_in_transaction(brain->learning);
        (void)learning_apply_pending(brain->learning);
    }
    ok = checkpoint_save(brain, dir);
    if (brain->learning != NULL) {
        if (restart_learning &&
            !learning_engine_start_in_transaction(brain->learning)) {
            ok = 0;
        }
        learning_engine_transaction_end(brain->learning);
    }
    return ok;
}

/* Aplica a regra de Hebb na rede de aprendizado da regiao adaptativa. */
void brain_plasticidade(Brain *brain, float taxa)
{
    NeuralNetwork *rede = NULL;

    if (brain == NULL || brain->adaptive == NULL) {
        return;
    }
    pthread_mutex_lock(&brain->lock);
    rede = region_find_network(brain->adaptive, REDE_APRENDIZADO);
    if (rede != NULL) {
        plasticity_apply(rede, taxa);
    }
    pthread_mutex_unlock(&brain->lock);
}

/* Armazena um padrao distribuido simples para um texto. */
void brain_distmem_store_text(Brain *brain, const char *text,
                              float importance)
{
    NeuralNetwork *rede_memoria = NULL;

    if (brain == NULL || text == NULL) {
        return;
    }
    pthread_mutex_lock(&brain->lock);
    rede_memoria = region_find_network(brain->memory_region, REDE_MEMORIA);
    if (rede_memoria != NULL && rede_memoria->neuron_count > 0) {
        unsigned long ids[8];
        float pesos[8];
        unsigned int n = rede_memoria->neuron_count < 8u
                             ? rede_memoria->neuron_count
                             : 8u;
        unsigned int i = 0;

        for (i = 0; i < n; i++) {
            ids[i] = rede_memoria->neurons[i].id;
            pesos[i] = 1.0f / (float)n;
        }
        distmem_store(brain->distmem, text, ids, pesos, n, importance);
    }
    pthread_mutex_unlock(&brain->lock);
}

int brain_load(Brain *brain, const char *dir)
{
    int ok = 0;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    ok = checkpoint_load(brain, dir);
    return ok;
}

/* Imprime um resumo do estado (neurônios, sinapses, palavras, memorias). */
void brain_stats(const Brain *brain)
{
    unsigned int neuronios = 0;
    unsigned int sinapses = 0;
    const NeuralRegion *regioes[4];
    int r = 0;

    if (brain == NULL) {
        printf("Cérebro: (nulo)\n");
        return;
    }
    regioes[0] = brain->cognitive;
    regioes[1] = brain->linguistic;
    regioes[2] = brain->memory_region;
    regioes[3] = brain->adaptive;
    for (r = 0; r < 4; r++) {
        if (regioes[r] != NULL) {
            neuronios += region_total_neurons(regioes[r]);
            sinapses += region_total_synapses(regioes[r]);
        }
    }
    printf("Cérebro \"%s\" (tick %lu)\n", brain->name, brain->tick);
    printf("  neurônios vivos: %u\n", neuronios);
    printf("  sinapses: %u\n", sinapses);
    printf("  palavras no léxico: %u\n", lexicon_count(brain->lexicon));
    printf("  conceitos: %u\n", semnet_concept_count(brain->semnet));
    printf("  relações semânticas: %u\n", semnet_relation_count(brain->semnet));
    printf("  padrões distribuídos: %u\n", distmem_count(brain->distmem));
    printf("  episódios: %u\n", episodic_count(brain->episodic));
    printf("  fatos: %u\n", semmem_count(brain->semmem));
    printf("  associações: %u\n", assoc_count(brain->assoc));
    printf("  experiências: %u\n", experience_count(brain->experiences));
    printf("  intenções ativas: %u\n",
           intention_count_active(brain->intentions));
    printf("  estado metabólico: %s (energia %.2f)\n",
           metabolism_state_name(brain->metabolism != NULL
                                     ? brain->metabolism->state
                                     : MET_REST),
           brain->metabolism != NULL ? brain->metabolism->energy : 0.0f);
}
