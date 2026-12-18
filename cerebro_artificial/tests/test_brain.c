/* test_brain.c - Testes da Etapa 10: integracao do cerebro.
 * Cobre brain_create/destroy, brain_learn_text + brain_respond,
 * pergunta sem conhecimento, brain_tick, brain_save/brain_load,
 * dialogue_respond e o ciclo de pensamento duplo (internal_process).
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "cognition/internal_thought.h"
#include "communication/dialogue.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "learning/autonomous_learning.h"
#include "learning/experience.h"
#include "learning/knowledge_gap.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "security/limits.h"
#include "security/permissions.h"
#include "storage/checkpoint.h"
#include "storage/checkpoint_internal.h"

static unsigned int testes_passaram = 0;
static unsigned int testes_total = 0;

/* Registra um teste: conta como passado se a condicao for verdadeira. */
#define TESTE(cond) do { \
    testes_total++; \
    if (cond) { \
        testes_passaram++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); \
    } \
} while (0)

static unsigned long brain_binding_id(const Brain *brain, const char *token)
{
    unsigned int i;

    if (brain == NULL || brain->learning == NULL || token == NULL) {
        return 0;
    }
    for (i = 0; i < brain->learning->binding_count; i++) {
        if (strcmp(brain->learning->bindings[i].token, token) == 0) {
            return brain->learning->bindings[i].neuron_id;
        }
    }
    return 0;
}

/* ---------- Criacao e destruicao ---------- */

static void teste_criar_destruir(void)
{
    Brain *b = brain_create("Teste");
    Limits lim = limits_default();
    Permissions perm = permissions_default();

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    TESTE(strcmp(b->name, "Teste") == 0);
    TESTE(b->tick == 0);
    TESTE(b->cognitive != NULL);
    TESTE(b->linguistic != NULL);
    TESTE(b->memory_region != NULL);
    TESTE(b->adaptive != NULL);
    TESTE(b->scheduler != NULL);
    TESTE(b->chars != NULL);
    TESTE(b->lexicon != NULL);
    TESTE(b->semnet != NULL);
    TESTE(b->wordgen != NULL);
    TESTE(b->autoreg != NULL);
    TESTE(b->distmem != NULL);
    TESTE(b->episodic != NULL);
    TESTE(b->semmem != NULL);
    TESTE(b->assoc != NULL);
    TESTE(b->verbal != NULL);
    TESTE(b->internal != NULL);
    TESTE(b->intentions != NULL);
    TESTE(b->learning != NULL);
    TESTE(b->metabolism != NULL);
    TESTE(b->experiences != NULL);
    /* Limites e permissoes padrao. */
    TESTE(lim.max_neurons == 10000);
    TESTE(lim.max_synapses == 100000);
    TESTE(lim.max_ram_mb == 512);
    TESTE(lim.max_thought_cycles == 100);
    TESTE(lim.max_intentions == 10);
    TESTE(limits_check_neurons(&lim, 5000) == 1);
    TESTE(limits_check_neurons(&lim, 20000) == 0);
    TESTE(perm.allow_growth == 1);
    TESTE(perm.allow_learning == 1);
    TESTE(permissions_check_growth(&perm) == 1);
    brain_destroy(b);
    brain_destroy(NULL); /* nao deve falhar */
}

static void teste_extrair_fato_argumentos(void)
{
    char sujeito[64] = "sentinela";
    char objeto[64] = "sentinela";

    TESTE(brain_extrair_fato("cachorro é animal", sujeito,
                             sizeof sujeito, objeto, sizeof objeto) == 1);
    TESTE(strcmp(sujeito, "cachorro") == 0);
    TESTE(strcmp(objeto, "animal") == 0);

    strcpy(sujeito, "sentinela");
    strcpy(objeto, "sentinela");
    TESTE(brain_extrair_fato("cachorro é animal", sujeito, 0,
                             objeto, sizeof objeto) == 0);
    TESTE(strcmp(sujeito, "sentinela") == 0);
    TESTE(brain_extrair_fato("cachorro é animal", sujeito,
                             sizeof sujeito, objeto, 0) == 0);
    TESTE(strcmp(objeto, "sentinela") == 0);
    TESTE(brain_extrair_fato("cachorro é animal", NULL, 0,
                             objeto, sizeof objeto) == 0);
    TESTE(brain_extrair_fato("cachorro é animal", sujeito,
                             sizeof sujeito, NULL, 0) == 0);
    TESTE(brain_extrair_fato(NULL, sujeito, sizeof sujeito,
                             objeto, sizeof objeto) == 0);
}

/* ---------- Aprender e responder ---------- */

static void teste_aprender_responder(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "cachorro é animal", 1);
    TESTE(lexicon_contains(b->lexicon, "cachorro") == 1);
    TESTE(lexicon_contains(b->lexicon, "animal") == 1);
    TESTE(semmem_count(b->semmem) >= 1);
    TESTE(episodic_count(b->episodic) >= 1);
    TESTE(experience_count(b->experiences) >= 1);
    TESTE(distmem_count(b->distmem) >= 1);

    soube = brain_respond(b, "o que é o cachorro?", resposta,
                          sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "animal") != NULL);
    /* A resposta agora e GERADA ("Cachorro é animal.", com
     * maiuscula inicial), nao a lembranca em minusculas. */
    TESTE(strstr(resposta, "Cachorro") != NULL ||
          strstr(resposta, "cachorro") != NULL);
    brain_destroy(b);
}

static void teste_negacao_nao_vira_fato(void)
{
    Brain *negativo = brain_create("Teste");
    Brain *positivo = brain_create("Teste");
    char sujeito[64];
    char objeto[64];
    char resposta[1024];
    char consulta[128];
    int soube = 0;

    TESTE(negativo != NULL && positivo != NULL);
    if (negativo == NULL || positivo == NULL) {
        brain_destroy(negativo);
        brain_destroy(positivo);
        return;
    }
    TESTE(brain_extrair_fato("O ferro N\xC3\x83O \xC3\xA9 metal.",
                             sujeito, sizeof sujeito, objeto,
                             sizeof objeto) == 0);
    brain_learn_text(negativo, "O ferro N\xC3\x83O \xC3\xA9 metal.", 1);
    TESTE(semmem_count(negativo->semmem) == 0);
    TESTE(semmem_query(negativo->semmem, "ferro", "\xC3\xA9", consulta,
                       sizeof consulta) == 0);
    TESTE(semnet_relation_count(negativo->semnet) == 0);
    TESTE(lexicon_contains(negativo->lexicon, "ferro") == 1);
    TESTE(episodic_count(negativo->episodic) == 1);
    soube = brain_respond(negativo, "o que é o ferro?", resposta,
                         sizeof resposta);
    TESTE(!soube || strstr(resposta, "não") != NULL ||
          strstr(resposta, "Não") != NULL || strstr(resposta, "nao") != NULL);

    brain_learn_text(positivo, "O ferro é metal.", 1);
    TESTE(semmem_fact_confidence(positivo->semmem, "ferro", "\xC3\xA9",
                                 "metal") > 0.89f);
    TESTE(semnet_relation_count(positivo->semnet) == 1);
    brain_destroy(negativo);
    brain_destroy(positivo);
}

/* ---------- Relacoes reconhecidas pelo aprendizado central ---------- */
static void teste_aprender_relacoes_semanticas(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    char relacionados[4][64];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int quantidade = 0;
    int encontrou = 0;
    int i = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "As baleias são mamíferos.", 1);
    brain_learn_text(b, "Os mamíferos são animais.", 1);
    brain_learn_text(b, "O livro de João.", 1);
    brain_learn_text(b, "João de Rio.", 1);
    TESTE(semmem_fact_confidence(b->semmem, "baleias", "são",
                                 "mamíferos") > 0.89f);
    TESTE(semmem_fact_confidence(b->semmem, "mamíferos", "são",
                                 "animais") > 0.89f);
    TESTE(semmem_fact_confidence(b->semmem, "livro", "de", "joão") >
          0.89f);
    TESTE(semmem_fact_confidence(b->semmem, "joão", "de", "rio") >
          0.89f);
    quantidade = semnet_related(b->semnet, "baleias", relacionados, 4);
    for (i = 0; i < quantidade; i++) {
        if (strcmp(relacionados[i], "mamíferos") == 0) {
            encontrou = 1;
        }
    }
    TESTE(encontrou == 1);
    TESTE(semmem_entails(b->semmem, "baleias", "são", "animais",
                         &confianca, &profundidade) == 1);
    TESTE(profundidade == 2 && confianca > 0.80f && confianca < 0.82f);
    TESTE(brain_respond(b, "as baleias são animais?", resposta,
                        sizeof resposta) == 1);
    TESTE(strstr(resposta, "2 elos") != NULL);
    TESTE(semmem_entails(b->semmem, "livro", "de", "joão",
                         &confianca, &profundidade) == 1);
    TESTE(semmem_entails(b->semmem, "livro", "de", "rio",
                         &confianca, &profundidade) == 0);
    brain_destroy(b);
}

/* ---------- Pergunta sem conhecimento: admite que nao sabe ---------- */

static void teste_pergunta_sem_conhecimento(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "cachorro é animal", 1);
    soube = brain_respond(b, "qual é a capital da França?", resposta,
                          sizeof resposta);
    TESTE(soube == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(strstr(resposta, "Senhor") != NULL);
    brain_destroy(b);
}

/* ---------- Tick: o tempo do cerebro avanca ---------- */

static void teste_tick(void)
{
    Brain *b = brain_create("Teste");
    Neuron *amostra = NULL;
    unsigned long antes = 0;
    float energia_antes = 0.0f;
    int i = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    learning_engine_stop(b->learning);
    if (b->linguistic != NULL && b->linguistic->network_count > 0 &&
        b->linguistic->networks[0] != NULL &&
        b->linguistic->networks[0]->neuron_count > 0) {
        amostra = &b->linguistic->networks[0]->neurons[0];
        energia_antes = amostra->energy;
    }
    antes = b->tick;
    brain_tick(b);
    TESTE(b->tick == antes + 1);
    TESTE(amostra != NULL && energia_antes - amostra->energy > 0.0109f &&
          energia_antes - amostra->energy < 0.0111f);
    for (i = 0; i < 9; i++) {
        brain_tick(b);
    }
    TESTE(b->tick == antes + 10); /* 10 ticks: consolidacao ja rodou */
    brain_stats(b); /* so verifica que nao falha */
    brain_destroy(b);
}

/* ---------- Diretorio portatil para o teste de checkpoint ---------- */

/* Monta um caminho de teste: $TMPDIR/<nome> quando existir, senao
 * ./<nome> no diretorio atual. No Termux o /tmp pode nao existir ou
 * nao ser gravavel, por isso o caminho nao e fixo em /tmp. */
static void caminho_teste(char *dst, size_t dst_size, const char *nome)
{
    const char *tmp = getenv("TMPDIR");

    if (tmp != NULL && tmp[0] != '\0') {
        snprintf(dst, dst_size, "%s/%s", tmp, nome);
    } else {
        snprintf(dst, dst_size, "./%s", nome);
    }
}

/* Remove os arquivos de um checkpoint de teste e o diretorio
 * (melhor esforco: ignora falhas). */
static void remover_diretorio_teste(const char *dir)
{
    static const char *arquivos[] = {
        "networks.bin", "adaptive_network.bin", "token_bindings.txt",
        "vocabulary.txt", "facts.txt", "episodes.txt", "concepts.txt",
        "relations.txt", "brain.json", NULL
    };
    int i = 0;

    for (i = 0; arquivos[i] != NULL; i++) {
        char caminho[1024];

        snprintf(caminho, sizeof caminho, "%.1000s/%s", dir,
                 arquivos[i]);
        remove(caminho);
    }
    rmdir(dir);
}

static int truncar_payload_rede_checkpoint(const char *path)
{
    unsigned char header[86];
    FILE *f;
    int ok;

    if (path == NULL) {
        return 0;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    ok = fread(header, 1, sizeof header, f) == sizeof header;
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        return 0;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(header, 1, sizeof header, f) == sizeof header;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

/* V2 usa cabeçalho fixo de 86 bytes e grava IDs como uint64 little-endian. */
static int substituir_primeiro_id_v2(const char *path, uint64_t id)
{
    unsigned char bytes[8];
    FILE *f;
    unsigned int i;
    int ok;

    if (path == NULL) {
        return 0;
    }
    for (i = 0; i < sizeof bytes; i++) {
        bytes[i] = (unsigned char)(id & UINT64_C(0xff));
        id >>= 8;
    }
    f = fopen(path, "r+b");
    if (f == NULL) {
        return 0;
    }
    ok = fseek(f, 86L, SEEK_SET) == 0 &&
         fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

/* Põe um escape Unicode truncado no último byte útil do buffer brain.json. */
static int escrever_json_escape_truncado(const char *path)
{
    static const char inicio[] = "{\"tick\":1,";
    static const char campo_nome[] = "\"nome\":\"";
    char conteudo[2047];
    size_t barra = sizeof conteudo - 2u;
    size_t campo = barra - (sizeof campo_nome - 1u);
    FILE *f;
    int ok;

    if (path == NULL) {
        return 0;
    }
    memset(conteudo, ' ', sizeof conteudo);
    memcpy(conteudo, inicio, sizeof inicio - 1u);
    memcpy(conteudo + campo, campo_nome, sizeof campo_nome - 1u);
    conteudo[barra] = '\\';
    conteudo[barra + 1u] = 'u';
    f = fopen(path, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(conteudo, 1, sizeof conteudo, f) == sizeof conteudo;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

/* ---------- Checkpoint: salvar, destruir, carregar ---------- */

static void teste_checkpoint(void)
{
    char dir[1024];
    char inexistente[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    unsigned long tick_salvo = 0;
    unsigned int neuronios_antes = 0;
    unsigned int pares_salvos = 0;
    char resposta[1024];

    caminho_teste(dir, sizeof dir, "cerebro_teste_checkpoint");
    caminho_teste(inexistente, sizeof inexistente,
                  "cerebro_diretorio_inexistente");

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "cachorro é animal", 1);
    brain_learn_text(b, "gato é animal", 1);
    brain_tick(b);
    brain_tick(b);
    tick_salvo = b->tick;
    pares_salvos = autoreg_pair_count(b->autoreg);
    neuronios_antes = region_total_neurons(b->linguistic);
    TESTE(brain_save(b, dir) == 1);
    brain_destroy(b);

    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 == NULL) {
        return;
    }
    /* A carga precisa substituir conhecimento e predições que já
     * existiam no cérebro de destino, não apenas acrescentar os novos. */
    brain_learn_text(b2, "elefante é mamífero", 1);
    TESTE(lexicon_contains(b2->lexicon, "elefante") == 1);
    TESTE(brain_load(b2, dir) == 1);
    /* O lexico voltou. */
    TESTE(lexicon_contains(b2->lexicon, "cachorro") == 1);
    TESTE(lexicon_contains(b2->lexicon, "gato") == 1);
    TESTE(lexicon_contains(b2->lexicon, "animal") == 1);
    TESTE(lexicon_contains(b2->lexicon, "elefante") == 0);
    TESTE(semmem_fact_confidence(b2->semmem, "elefante", "é",
                                 "mamífero") < 0.0f);
    TESTE(semnet_find_concept(b2->semnet, "elefante") == NULL);
    TESTE(episodic_count(b2->episodic) == 2);
    TESTE(autoreg_pair_count(b2->autoreg) == pares_salvos);
    /* O nome e o tick voltaram do brain.json. */
    TESTE(strcmp(b2->name, "Teste") == 0);
    TESTE(b2->tick == tick_salvo);
    /* A rede linguistica voltou do networks.bin. */
    TESTE(region_total_neurons(b2->linguistic) == neuronios_antes);
    TESTE(region_total_neurons(b2->linguistic) > 0);
    /* O cerebro carregado continua funcional: agora "olá" e uma
     * saudacao e recebe resposta (antes era "nao sei"). */
    TESTE(dialogue_respond(b2, "olá", resposta, sizeof resposta) == 1);
    TESTE(strstr(resposta, "Olá") != NULL);
    TESTE(resposta[0] != '\0');
    /* Recarregar o mesmo checkpoint não pode duplicar dados nem pesos. */
    TESTE(brain_load(b2, dir) == 1);
    TESTE(episodic_count(b2->episodic) == 2);
    TESTE(semmem_count(b2->semmem) == 2);
    TESTE(autoreg_pair_count(b2->autoreg) == pares_salvos);
    brain_destroy(b2);

    /* Carregar de diretorio inexistente deve falhar sem quebrar nada. */
    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 != NULL) {
        TESTE(brain_load(b2, inexistente) == 0);
        brain_destroy(b2);
    }
    remover_diretorio_teste(dir);
}

/* ---------- Checkpoint de tipos explícitos e compatibilidade legada ---------- */

static void teste_checkpoint_tipo_entidade_legado(void)
{
    char dir[1024];
    char caminho_fatos[1100];
    Brain *origem = brain_create("Origem tipada");
    Brain *destino = brain_create("Destino");
    FILE *arquivo = NULL;
    unsigned int fatos_antes = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_tipo_entidade_legado");
    remover_diretorio_teste(dir);
    TESTE(origem != NULL && destino != NULL);
    if (origem == NULL || destino == NULL) {
        goto limpeza;
    }
    brain_learn_text(origem, "Tóquio é uma cidade.", 1);
    TESTE(semmem_entity_type(origem->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);
    brain_learn_text(origem, "Roma é uma cidade.", 1);
    brain_learn_text(origem, "Roma é um país.", 1);
    TESTE(semmem_entity_type(origem->semmem, "Roma") ==
          SEMANTIC_ENTITY_UNKNOWN);
    brain_learn_text(origem, "Brasil é um país.", 1);
    TESTE(semmem_entity_type(origem->semmem, "Brasil") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_add_fact_typed(origem->semmem, "Quioto", "é", "cidade",
                                0.0004f, SEMANTIC_ENTITY_CITY) == 1);
    TESTE(semmem_entity_type(origem->semmem, "Quioto") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_add_fact_typed(origem->semmem, "Busan", "é", "cidade",
                                0.0f, SEMANTIC_ENTITY_CITY) == 1);
    TESTE(semmem_entity_type(origem->semmem, "Busan") ==
          SEMANTIC_ENTITY_UNKNOWN);
    if (!brain_save(origem, dir)) {
        TESTE(0);
        goto limpeza;
    }
    TESTE(brain_load(destino, dir) == 1);
    TESTE(semmem_entity_type(destino->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(destino->semmem, "Roma") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(destino->semmem, "Brasil") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(destino->semmem, "Quioto") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_fact_confidence(destino->semmem, "Quioto", "é",
                                 "cidade") > 0.0003f &&
          semmem_fact_confidence(destino->semmem, "Quioto", "é",
                                 "cidade") < 0.0005f);
    TESTE(semmem_entity_type(destino->semmem, "Busan") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_add_fact(destino->semmem, "Busan", "é", "cidade",
                          0.2f) == 1);
    TESTE(semmem_entity_type(destino->semmem, "Busan") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_add_fact(destino->semmem, "tóquio", "é",
                          "uma cidade", 0.9f) == 1);
    TESTE(semmem_entity_type(destino->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);

    snprintf(caminho_fatos, sizeof caminho_fatos, "%s/facts.txt", dir);
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo, "tóquio|é|uma cidade|0.900|9\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;
    TESTE(brain_load(destino, dir) == 0);
    TESTE(semmem_entity_type(destino->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);

    /* Um tipo em fato que não é uma declaração explícita é inválido; a falha
     * preserva a memória ativa. */
    fatos_antes = semmem_count(destino->semmem);
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo, "Lisboa|ama|Marta|0.900|1\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;
    TESTE(brain_load(destino, dir) == 0);
    TESTE(semmem_count(destino->semmem) == fatos_antes);
    TESTE(semmem_entity_type(destino->semmem, "tóquio") ==
          SEMANTIC_ENTITY_CITY);

    /* Duplicatas de checkpoint: o registro explicitamente tipado não pode
     * perder o tipo quando outro registro legado Unknown vem depois. */
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo,
                  "Roma|é|cidade|0.700\nRoma|é|cidade|0.900|1\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;
    TESTE(brain_load(destino, dir) == 1);
    TESTE(semmem_count(destino->semmem) == 1);
    TESTE(semmem_entity_type(destino->semmem, "Roma") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_fact_confidence(destino->semmem, "Roma", "é", "cidade") >
          0.899f);

    /* Regrava apenas facts.txt no formato histórico de quatro campos. */
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo, "tóquio|é|uma cidade|0.900\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;

    TESTE(brain_load(destino, dir) == 1);
    TESTE(semmem_entity_type(destino->semmem, "tóquio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(auto_register_gap(destino, "qual é a capital do Japão?") == 1);
    TESTE(auto_check_gaps_for_text(
              destino, "A capital do Japão é Tóquio.") == 0);
    TESTE(gaps_count_open(destino->gaps) == 1);

limpeza:
    if (arquivo != NULL) {
        fclose(arquivo);
    }
    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

/* ---------- Ciclo integrado: capital, checkpoint e fato legado Unknown ---------- */

static void teste_ciclo_capital_tipado_checkpoint_legado(void)
{
    char dir[1024];
    char caminho_fatos[1100];
    char resposta[1024];
    const char *pergunta = "qual é a capital do Japão?";
    Brain *origem = brain_create("Origem");
    Brain *destino = NULL;
    Brain *legado = NULL;
    Brain *legado_pais = NULL;
    FILE *arquivo = NULL;

    caminho_teste(dir, sizeof dir, "cerebro_teste_capital_tipado_legado");
    remover_diretorio_teste(dir);
    snprintf(caminho_fatos, sizeof caminho_fatos, "%s/facts.txt", dir);
    TESTE(origem != NULL);
    if (origem == NULL) {
        goto limpeza;
    }

    brain_learn_text(origem, "Tóquio é uma cidade.", 1);
    TESTE(semmem_entity_type(origem->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);
    brain_learn_text(origem, "Japão é um país.", 1);
    TESTE(semmem_entity_type(origem->semmem, "Japão") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(auto_register_gap(origem, pergunta) == 1);
    TESTE(gaps_get(origem->gaps, 0)->expected_type ==
          SEMANTIC_ENTITY_CITY);
    TESTE(gaps_get(origem->gaps, 0)->expected_context_type ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(auto_check_gaps_for_text(
              origem, "A capital do Japão é antiga.") == 0);
    TESTE(gaps_count_open(origem->gaps) == 1);

    brain_learn_text(origem, "A capital do Japão é Tóquio.", 1);
    TESTE(auto_check_gaps_for_text(
              origem, "A capital do Japão é Tóquio.") == 1);
    TESTE(gaps_count_open(origem->gaps) == 0);
    TESTE(brain_save(origem, dir) == 1);

    destino = brain_create("Destino");
    TESTE(destino != NULL);
    if (destino == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(destino, dir) == 1);
    TESTE(semmem_entity_type(destino->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(destino->semmem, "Japão") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(brain_respond(destino, pergunta, resposta, sizeof resposta) == 1);
    TESTE(strstr(resposta, "Tóquio") != NULL ||
          strstr(resposta, "tóquio") != NULL);

    /* Converte o registro City do checkpoint para o formato legado de
     * quatro campos, mantendo os episódios aprendidos para a consulta. */
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo,
                  "tóquio|é|uma cidade|0.900\n"
                  "japão|é|um país|0.900|2\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;

    legado = brain_create("Legado");
    TESTE(legado != NULL);
    if (legado == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(legado, dir) == 1);
    TESTE(semmem_entity_type(legado->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(legado->semmem, "Japão") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(brain_respond(legado, pergunta, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(auto_register_gap(legado, pergunta) == 1);
    TESTE(auto_check_gaps_for_text(
              legado, "A capital do Japão é Tóquio.") == 0);
    TESTE(gaps_count_open(legado->gaps) == 1);

    /* O inverso também falha fechado: candidato City conhecido, mas o
     * registro histórico de Country sem quinto campo continua Unknown. */
    arquivo = fopen(caminho_fatos, "w");
    TESTE(arquivo != NULL);
    if (arquivo == NULL) {
        goto limpeza;
    }
    TESTE(fprintf(arquivo,
                  "tóquio|é|uma cidade|0.900|1\n"
                  "japão|é|um país|0.900\n") > 0);
    TESTE(fclose(arquivo) == 0);
    arquivo = NULL;
    legado_pais = brain_create("País legado");
    TESTE(legado_pais != NULL);
    if (legado_pais == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(legado_pais, dir) == 1);
    TESTE(semmem_entity_type(legado_pais->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(legado_pais->semmem, "Japão") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(brain_respond(legado_pais, pergunta, resposta, sizeof resposta) ==
          0);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(auto_register_gap(legado_pais, pergunta) == 1);
    TESTE(auto_check_gaps_for_text(
              legado_pais, "A capital do Japão é Tóquio.") == 0);
    TESTE(gaps_count_open(legado_pais->gaps) == 1);

limpeza:
    if (arquivo != NULL) {
        fclose(arquivo);
    }
    brain_destroy(origem);
    brain_destroy(destino);
    brain_destroy(legado);
    brain_destroy(legado_pais);
    remover_diretorio_teste(dir);
}

static void teste_dialogo_capital_ambiguo_cidades_tipadas(void)
{
    const char *pergunta = "qual é a capital do Japão?";
    const char *pergunta_curta = "qual a capital do Japão?";
    const char *pergunta_sem_artigo = "qual capital do Japão?";
    char dir_tokio[1024];
    char dir_osaka[1024];
    char dir_unico[1024];
    char resposta[1024];
    Brain *tokio_primeiro = brain_create("Conflito A");
    Brain *tokio_primeiro_recarregado = NULL;
    Brain *osaka_primeiro = brain_create("Conflito B");
    Brain *osaka_primeiro_recarregado = NULL;
    Brain *candidato_unico = brain_create("Sem conflito");
    Brain *candidato_unico_recarregado = NULL;
    int respondeu = 0;

    caminho_teste(dir_tokio, sizeof dir_tokio,
                  "cerebro_teste_capital_conflito_tokio_primeiro");
    caminho_teste(dir_osaka, sizeof dir_osaka,
                  "cerebro_teste_capital_conflito_osaka_primeiro");
    caminho_teste(dir_unico, sizeof dir_unico,
                  "cerebro_teste_capital_candidato_unico");
    remover_diretorio_teste(dir_tokio);
    remover_diretorio_teste(dir_osaka);
    remover_diretorio_teste(dir_unico);

    TESTE(tokio_primeiro != NULL && osaka_primeiro != NULL &&
          candidato_unico != NULL);
    if (tokio_primeiro == NULL || osaka_primeiro == NULL ||
        candidato_unico == NULL) {
        goto limpeza;
    }

    brain_learn_text(tokio_primeiro, "Tóquio é uma cidade.", 1);
    brain_learn_text(tokio_primeiro, "Osaka é uma cidade.", 1);
    brain_learn_text(tokio_primeiro, "Japão é um país.", 1);
    TESTE(semmem_entity_type(tokio_primeiro->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(tokio_primeiro->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY);
    brain_learn_text(tokio_primeiro, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(tokio_primeiro, "A capital do Japão é Osaka.", 1);
    respondeu = brain_respond(tokio_primeiro, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    respondeu = brain_respond(tokio_primeiro, pergunta_curta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    respondeu = brain_respond(tokio_primeiro, pergunta_sem_artigo, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(brain_save(tokio_primeiro, dir_tokio) == 1);
    tokio_primeiro_recarregado = brain_create("Conflito A recarregado");
    TESTE(tokio_primeiro_recarregado != NULL);
    if (tokio_primeiro_recarregado == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(tokio_primeiro_recarregado, dir_tokio) == 1);
    TESTE(semmem_entity_type(tokio_primeiro_recarregado->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(tokio_primeiro_recarregado->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(tokio_primeiro_recarregado->semmem, "Japão") ==
              SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_fact_confidence(tokio_primeiro_recarregado->semmem,
                                 "capital", "é", "tóquio") > 0.0f &&
          semmem_fact_confidence(tokio_primeiro_recarregado->semmem,
                                 "capital", "é", "osaka") > 0.0f);
    respondeu = brain_respond(tokio_primeiro_recarregado, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(strstr(resposta, "tóquio") == NULL &&
          strstr(resposta, "osaka") == NULL);
    respondeu = brain_respond(tokio_primeiro_recarregado, pergunta_curta,
                              resposta, sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    respondeu = brain_respond(tokio_primeiro_recarregado, pergunta_sem_artigo,
                              resposta, sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);

    brain_learn_text(osaka_primeiro, "Tóquio é uma cidade.", 1);
    brain_learn_text(osaka_primeiro, "Osaka é uma cidade.", 1);
    brain_learn_text(osaka_primeiro, "Japão é um país.", 1);
    brain_learn_text(osaka_primeiro, "A capital do Japão é Osaka.", 1);
    brain_learn_text(osaka_primeiro, "A capital do Japão é Tóquio.", 1);
    respondeu = brain_respond(osaka_primeiro, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(brain_save(osaka_primeiro, dir_osaka) == 1);
    osaka_primeiro_recarregado = brain_create("Conflito B recarregado");
    TESTE(osaka_primeiro_recarregado != NULL);
    if (osaka_primeiro_recarregado == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(osaka_primeiro_recarregado, dir_osaka) == 1);
    TESTE(semmem_entity_type(osaka_primeiro_recarregado->semmem, "Tóquio") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(osaka_primeiro_recarregado->semmem, "Osaka") ==
              SEMANTIC_ENTITY_CITY &&
          semmem_entity_type(osaka_primeiro_recarregado->semmem, "Japão") ==
              SEMANTIC_ENTITY_COUNTRY);
    respondeu = brain_respond(osaka_primeiro_recarregado, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(strstr(resposta, "tóquio") == NULL &&
          strstr(resposta, "osaka") == NULL);

    brain_learn_text(candidato_unico, "Tóquio é uma cidade.", 1);
    brain_learn_text(candidato_unico, "Japão é um país.", 1);
    brain_learn_text(candidato_unico, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(candidato_unico, "Paris é uma cidade.", 1);
    brain_learn_text(candidato_unico, "França é um país.", 1);
    brain_learn_text(candidato_unico, "A capital da França é Paris.", 1);
    brain_learn_text(candidato_unico, "Lisboa é uma cidade.", 1);
    brain_learn_text(candidato_unico, "Portugal é um país.", 1);
    brain_learn_text(candidato_unico, "A capital de Portugal é Lisboa.", 1);
    respondeu = brain_respond(candidato_unico, pergunta_sem_artigo,
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    respondeu = brain_respond(candidato_unico, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    respondeu = brain_respond(candidato_unico, pergunta_curta,
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    respondeu = brain_respond(candidato_unico, "qual a capital de Japão?",
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    respondeu = brain_respond(candidato_unico, "qual capital da França?",
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital da França é Paris.") == 0);
    respondeu = brain_respond(candidato_unico, "qual capital de Portugal?",
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital de Portugal é Lisboa.") == 0);
    TESTE(brain_save(candidato_unico, dir_unico) == 1);
    candidato_unico_recarregado = brain_create("Único recarregado");
    TESTE(candidato_unico_recarregado != NULL);
    if (candidato_unico_recarregado == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(candidato_unico_recarregado, dir_unico) == 1);
    TESTE(semmem_entity_type(candidato_unico_recarregado->semmem, "Tóquio") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_entity_type(candidato_unico_recarregado->semmem, "Japão") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_fact_confidence(candidato_unico_recarregado->semmem,
                                 "capital", "é", "tóquio") > 0.0f);
    respondeu = brain_respond(candidato_unico_recarregado, pergunta, resposta,
                              sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    respondeu = brain_respond(candidato_unico_recarregado, pergunta_curta,
                              resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    respondeu = brain_respond(candidato_unico_recarregado,
                              pergunta_sem_artigo, resposta, sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital do Japão é Tóquio.") == 0);
    respondeu = brain_respond(candidato_unico_recarregado,
                              "qual capital da França?", resposta,
                              sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital da França é Paris.") == 0);
    respondeu = brain_respond(candidato_unico_recarregado,
                              "qual capital de Portugal?", resposta,
                              sizeof resposta);
    TESTE(respondeu == 1);
    TESTE(strcmp(resposta, "A capital de Portugal é Lisboa.") == 0);

limpeza:
    brain_destroy(tokio_primeiro);
    brain_destroy(tokio_primeiro_recarregado);
    brain_destroy(osaka_primeiro);
    brain_destroy(osaka_primeiro_recarregado);
    brain_destroy(candidato_unico);
    brain_destroy(candidato_unico_recarregado);
    remover_diretorio_teste(dir_tokio);
    remover_diretorio_teste(dir_osaka);
    remover_diretorio_teste(dir_unico);
}

static void verificar_capital_recusada(Brain *brain, const char *pergunta,
                                      const char *resposta_proibida)
{
    char resposta[1024];
    int resultado = brain_respond(brain, pergunta, resposta, sizeof resposta);

    TESTE(resultado == 0);
    TESTE(strstr(resposta, resposta_proibida) == NULL);
    TESTE(strstr(resposta, "Não sei") != NULL &&
          (strstr(resposta, "consulta de capital") != NULL ||
           strstr(resposta, "declaração explícita de que o termo consultado") !=
               NULL));
}

static void teste_dialogo_capital_curto_exige_evidencia(void)
{
    const char *pergunta_japao = "qual a capital do Japão?";
    const char *pergunta_japao_sem_artigo = "qual capital do Japão?";
    const char *pergunta_franca = "qual a capital da França?";
    char resposta[1024];
    Brain *b = brain_create("Capital sem evidência");
    Brain *consulta_city = brain_create("Consulta com sujeito City");
    Brain *fora_template = brain_create("Pergunta fora do template");
    Brain *fora_template_com_country =
        brain_create("Sufixo após Country conhecido");

    TESTE(b != NULL && consulta_city != NULL && fora_template != NULL &&
          fora_template_com_country != NULL);
    if (b == NULL || consulta_city == NULL || fora_template == NULL ||
        fora_template_com_country == NULL) {
        brain_destroy(b);
        brain_destroy(consulta_city);
        brain_destroy(fora_template);
        brain_destroy(fora_template_com_country);
        return;
    }
    brain_learn_text(fora_template_com_country, "Japão é um país.", 1);
    brain_learn_text(fora_template_com_country, "Paris é uma cidade.", 1);
    brain_learn_text(b, "Tóquio é uma cidade.", 1);
    TESTE(brain_respond(b, pergunta_japao, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(gaps_get(b->gaps, 0) != NULL &&
          gaps_get(b->gaps, 0)->expected_type == SEMANTIC_ENTITY_CITY &&
          gaps_get(b->gaps, 0)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);
    TESTE(brain_respond(b, pergunta_japao_sem_artigo, resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "declaração explícita") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(gaps_get(b->gaps, 1) != NULL &&
          gaps_get(b->gaps, 1)->expected_type == SEMANTIC_ENTITY_CITY &&
          gaps_get(b->gaps, 1)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);

    /* Com Country conhecido, a ausência de evidência de capital também
     * permanece sem resposta em vez de cair no recuperador genérico. */
    brain_learn_text(b, "Japão é um país.", 1);
    TESTE(brain_respond(b, pergunta_japao, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "capital") != NULL);
    TESTE(brain_respond(b, pergunta_japao_sem_artigo, resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "falta um fato de capital") != NULL);
    brain_learn_text(b, "A capital do Japão é antiga.", 1);
    TESTE(brain_respond(b, pergunta_japao_sem_artigo, resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "falta um fato de capital") != NULL);
    TESTE(strstr(resposta, "antiga") == NULL);

    brain_learn_text(b, "A capital do Japão é Tóquio.", 1);
    TESTE(brain_respond(b, pergunta_franca, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "Não sei") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(brain_respond(b, "qual capital da França?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "declaração explícita") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);

    brain_learn_text(consulta_city, "Paris é uma cidade.", 1);
    brain_learn_text(consulta_city, "Tóquio é uma cidade.", 1);
    brain_learn_text(consulta_city, "A capital de Paris é Tóquio.", 1);
    TESTE(semmem_entity_type(consulta_city->semmem, "Paris") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(brain_respond(consulta_city, "qual é a capital de Paris?",
                        resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "país") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(gaps_get(consulta_city->gaps, 0) != NULL &&
          gaps_get(consulta_city->gaps, 0)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);
    TESTE(brain_respond(consulta_city, "qual capital de Paris?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "declaração explícita") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(gaps_get(consulta_city->gaps, 1) != NULL &&
          gaps_get(consulta_city->gaps, 1)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);

    /* Um modificador não pode recuperar fatos parciais pelo gerador genérico. */
    verificar_capital_recusada(fora_template,
                               "qual capital do Japão para você?", "Tóquio");
    verificar_capital_recusada(fora_template_com_country,
                               "qual capital do Japão mesmo?", "Japão é um país");
    verificar_capital_recusada(fora_template_com_country,
                               "qual capital de Paris mesmo?", "Tóquio");
    brain_destroy(b);
    brain_destroy(consulta_city);
    brain_destroy(fora_template);
    brain_destroy(fora_template_com_country);
}

static void teste_dialogo_capital_contracoes_plurais(void)
{
    const char *pergunta_estados = "qual a capital dos Estados Unidos?";
    const char *pergunta_eua = "qual a capital dos EUA?";
    const char *pergunta_filipinas = "qual a capital das Filipinas?";
    char resposta[1024];
    Brain *corpus = brain_create("Contração com corpus");
    Brain *eua_explicito = brain_create("Sigla explicitamente ensinada");
    Brain *filipinas_explicita = brain_create("Filipinas explicitamente ensinada");
    Brain *sufixos = brain_create("Sufixos fora do template");
    AutoLearnStats stats;
    const KnowledgeGap *lacuna = NULL;

    TESTE(corpus != NULL && eua_explicito != NULL &&
          filipinas_explicita != NULL && sufixos != NULL);
    if (corpus == NULL || eua_explicito == NULL ||
        filipinas_explicita == NULL || sufixos == NULL) {
        goto limpeza;
    }

    /* O corpus padrão já fornece Country, City e o fato para a forma longa. */
    TESTE(auto_register_gap(corpus, pergunta_estados) == 1);
    lacuna = gaps_get(corpus->gaps, 0);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    auto_stats_init(&stats);
    TESTE(auto_learn_file(corpus, "data/fatos_mundo.txt", &stats) == 1);
    TESTE(stats.lacunas_resolvidas == 1);
    TESTE(gaps_count_open(corpus->gaps) == 0);
    TESTE(semmem_entity_type(corpus->semmem, "Estados Unidos") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(corpus->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(brain_respond(corpus, pergunta_estados, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital dos Estados Unidos é Washington.") == 0);

    /* O corpus declara um alias explícito; ele não promove EUA a Country. */
    TESTE(semmem_entity_type(corpus->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(corpus->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") > 0.0f);
    TESTE(brain_respond(corpus, pergunta_eua, resposta, sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital dos Estados Unidos é Washington.") == 0);
    brain_learn_text(eua_explicito, "Estados Unidos é um país.", 1);
    brain_learn_text(eua_explicito, "Washington é uma cidade.", 1);
    brain_learn_text(eua_explicito,
                     "A capital dos Estados Unidos é Washington.", 1);
    brain_learn_text(eua_explicito, "EUA é sigla de Estados Unidos.", 1);
    TESTE(semmem_entity_type(eua_explicito->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(eua_explicito->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(semmem_fact_confidence(eua_explicito->semmem, "eua", "é",
                                 "sigla de estados unidos") < 0.0f);
    TESTE(brain_respond(eua_explicito, pergunta_eua, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital dos Estados Unidos é Washington.") == 0);

    /* Não há Filipinas no corpus padrão; a fixture ensina os dois tipos e
     * o fato de capital para testar a contração das. */
    TESTE(auto_register_gap(filipinas_explicita, pergunta_filipinas) == 1);
    lacuna = gaps_get(filipinas_explicita->gaps, 0);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
    brain_learn_text(filipinas_explicita, "Filipinas é um país.", 1);
    brain_learn_text(filipinas_explicita, "Manila é uma cidade.", 1);
    brain_learn_text(filipinas_explicita,
                     "A capital das Filipinas é Manila.", 1);
    TESTE(semmem_entity_type(filipinas_explicita->semmem, "Filipinas") ==
          SEMANTIC_ENTITY_COUNTRY);
    TESTE(semmem_entity_type(filipinas_explicita->semmem, "Manila") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(brain_respond(filipinas_explicita, pergunta_filipinas, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital das Filipinas é Manila.") == 0);
    TESTE(brain_respond(filipinas_explicita,
                        "qual é a capital das Filipinas?", resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital das Filipinas é Manila.") == 0);

    /* Sufixos ou modificadores não devem ser absorvidos nem cair no fallback. */
    brain_learn_text(sufixos, "Estados Unidos é um país.", 1);
    brain_learn_text(sufixos, "EUA é um país.", 1);
    brain_learn_text(sufixos, "Japão é um país.", 1);
    brain_learn_text(sufixos, "Filipinas é um país.", 1);
    verificar_capital_recusada(sufixos,
                               "qual a capital dos Estados Unidos mesmo?",
                               "Estados Unidos é um país");
    verificar_capital_recusada(sufixos, "qual a capital dos EUA mesmo?",
                               "EUA é um país");
    verificar_capital_recusada(sufixos,
                               "qual a capital das Filipinas mesmo?",
                               "Filipinas é um país");
    verificar_capital_recusada(sufixos, "qual a capital do Japão mesmo?",
                               "Japão é um país");
    verificar_capital_recusada(sufixos,
                               "qual a capital dos Estados Unidos para você?",
                               "Estados Unidos é um país");

limpeza:
    brain_destroy(corpus);
    brain_destroy(eua_explicito);
    brain_destroy(filipinas_explicita);
    brain_destroy(sufixos);
}

static void teste_dialogo_capital_eliptico_contracoes(void)
{
    static const struct {
        const char *pergunta;
        const char *pais;
        const char *declaracao_pais;
        const char *cidade;
        const char *declaracao_cidade;
        const char *fato_capital;
        const char *resposta;
    } casos[] = {
        {"capital de Portugal?", "Portugal", "Portugal é um país.",
         "Lisboa", "Lisboa é uma cidade.",
         "A capital de Portugal é Lisboa.", "A capital de Portugal é Lisboa."},
        {"capital do Japão?", "Japão", "Japão é um país.",
         "Tóquio", "Tóquio é uma cidade.",
         "A capital do Japão é Tóquio.", "A capital do Japão é Tóquio."},
        {"capital da França?", "França", "França é um país.",
         "Paris", "Paris é uma cidade.",
         "A capital da França é Paris.", "A capital da França é Paris."},
        {"capital dos Estados Unidos?", "Estados Unidos",
         "Estados Unidos é um país.", "Washington",
         "Washington é uma cidade.",
         "A capital dos Estados Unidos é Washington.",
         "A capital dos Estados Unidos é Washington."},
        {"capital das Filipinas?", "Filipinas", "Filipinas é um país.",
         "Manila", "Manila é uma cidade.",
         "A capital das Filipinas é Manila.", "A capital das Filipinas é Manila."}
    };
    char resposta[1024];
    Brain *com_evidencia = brain_create("Capital elíptica com evidência");
    Brain *lacunas = brain_create("Lacunas elípticas tipadas");
    Brain *sem_pais = brain_create("Capital elíptica sem Country");
    Brain *sem_cidade = brain_create("Capital elíptica sem City");
    Brain *sem_fato = brain_create("Capital elíptica sem fato");
    Brain *contexto_city = brain_create("Capital elíptica com contexto City");
    Brain *ambiguo = brain_create("Capital elíptica ambígua");
    Brain *sufixos = brain_create("Capital elíptica fora do template");
    const KnowledgeGap *lacuna = NULL;
    unsigned int i = 0;

    TESTE(com_evidencia != NULL && lacunas != NULL && sem_pais != NULL &&
          sem_cidade != NULL && sem_fato != NULL && contexto_city != NULL &&
          ambiguo != NULL && sufixos != NULL);
    if (com_evidencia == NULL || lacunas == NULL || sem_pais == NULL ||
        sem_cidade == NULL || sem_fato == NULL || contexto_city == NULL ||
        ambiguo == NULL || sufixos == NULL) {
        goto limpeza;
    }

    /* Os cinco artigos/preposições são templates exatos, com City como
     * resposta esperada e Country como contexto da lacuna. */
    for (i = 0; i < sizeof casos / sizeof casos[0]; i++) {
        TESTE(auto_register_gap(lacunas, casos[i].pergunta) == 1);
        lacuna = gaps_get(lacunas->gaps, i);
        TESTE(lacuna != NULL &&
              lacuna->expected_type == SEMANTIC_ENTITY_CITY &&
              lacuna->expected_context_type == SEMANTIC_ENTITY_COUNTRY);
        brain_learn_text(com_evidencia, casos[i].declaracao_pais, 1);
        brain_learn_text(com_evidencia, casos[i].declaracao_cidade, 1);
        brain_learn_text(com_evidencia, casos[i].fato_capital, 1);
        TESTE(brain_respond(com_evidencia, casos[i].pergunta, resposta,
                            sizeof resposta) == 1);
        TESTE(strcmp(resposta, casos[i].resposta) == 0);
    }

    /* Sem tipo Country ou sem cidade explicitamente tipada, o template
     * continua fail-closed, mesmo quando existe texto parecido com a resposta. */
    brain_learn_text(sem_pais, "Tóquio é uma cidade.", 1);
    brain_learn_text(sem_pais, "A capital do Japão é Tóquio.", 1);
    TESTE(brain_respond(sem_pais, "capital do Japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "declaração explícita") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);
    TESTE(gaps_get(sem_pais->gaps, 0) != NULL &&
          gaps_get(sem_pais->gaps, 0)->expected_type == SEMANTIC_ENTITY_CITY &&
          gaps_get(sem_pais->gaps, 0)->expected_context_type ==
              SEMANTIC_ENTITY_COUNTRY);

    brain_learn_text(sem_cidade, "Japão é um país.", 1);
    brain_learn_text(sem_cidade, "A capital do Japão é Tóquio.", 1);
    TESTE(brain_respond(sem_cidade, "capital do Japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "cidade explicitamente tipada") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);

    brain_learn_text(sem_fato, "Japão é um país.", 1);
    brain_learn_text(sem_fato, "Tóquio é uma cidade.", 1);
    TESTE(brain_respond(sem_fato, "capital do Japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "falta um fato de capital") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);

    brain_learn_text(contexto_city, "Paris é uma cidade.", 1);
    brain_learn_text(contexto_city, "Tóquio é uma cidade.", 1);
    brain_learn_text(contexto_city, "A capital de Paris é Tóquio.", 1);
    TESTE(brain_respond(contexto_city, "capital de Paris?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "país") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "tóquio") == NULL);

    brain_learn_text(ambiguo, "Japão é um país.", 1);
    brain_learn_text(ambiguo, "Tóquio é uma cidade.", 1);
    brain_learn_text(ambiguo, "Osaka é uma cidade.", 1);
    brain_learn_text(ambiguo, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(ambiguo, "A capital do Japão é Osaka.", 1);
    TESTE(brain_respond(ambiguo, "capital do Japão?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "Osaka") == NULL);

    /* Modificadores e pontuação ausente não recuperam fatos pelo fluxo genérico. */
    brain_learn_text(sufixos, "Japão é um país.", 1);
    verificar_capital_recusada(sufixos, "capital do Japão mesmo?", "Japão é um país");
    verificar_capital_recusada(sufixos, "capital do Japão para você?",
                               "Japão é um país");
    verificar_capital_recusada(sufixos, "capital do Japão? depois",
                               "Japão é um país");
    verificar_capital_recusada(sufixos, "capital do Japão", "Japão é um país");
    TESTE(auto_register_gap(lacunas, "capital do Japão mesmo?") == 1);
    lacuna = gaps_get(lacunas->gaps, 5);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(auto_register_gap(lacunas, "capital do Japão para você?") == 1);
    lacuna = gaps_get(lacunas->gaps, 6);
    TESTE(lacuna != NULL &&
          lacuna->expected_type == SEMANTIC_ENTITY_UNKNOWN &&
          lacuna->expected_context_type == SEMANTIC_ENTITY_UNKNOWN);
    TESTE(auto_register_gap(lacunas, "capital do Japão") == 0);

limpeza:
    brain_destroy(com_evidencia);
    brain_destroy(lacunas);
    brain_destroy(sem_pais);
    brain_destroy(sem_cidade);
    brain_destroy(sem_fato);
    brain_destroy(contexto_city);
    brain_destroy(ambiguo);
    brain_destroy(sufixos);
}

static void teste_fronteiras_alias_e_templates_capital(void)
{
    static const struct {
        const char *pergunta;
        const char *resposta;
    } positivas[] = {
        {"capital dos EUA?", "A capital dos Estados Unidos é Washington."},
        {"CAPITAL DOS EUA?", "A capital dos Estados Unidos é Washington."},
        {"capital dos eua?", "A capital dos Estados Unidos é Washington."},
        {"qual a capital dos ESTADOS UNIDOS?",
         "A capital dos Estados Unidos é Washington."},
        {"CAPITAL DO JAPÃO?", "A capital do Japão é Tóquio."},
        {"qual a capital da FRANÇA?", "A capital da França é Paris."},
        {"qual a capital da Franc\xCC\xA7" "a?",
         "A capital da França é Paris."}
    };
    static const struct {
        const char *pergunta;
        const char *resposta_proibida;
    } negativas[] = {
        {"capital dos EUAx?", "Washington"},
        {"capital dos EUA-extra?", "Washington"},
        {"capital dos xEUA?", "Washington"},
        {"capital dos EÚA?", "Washington"},
        {"capital dos Estados Unidosx?", "Washington"},
        {"capital dos Estados Unidos extra?", "Washington"},
        {"capital de Estados Unidos extra?", "Washington"},
        {"capital de antigo Estados Unidos?", "Washington"},
        {"capital do Japão extra?", "Tóquio"},
        {"capital de Brasil novo?", "Brasília"},
        {"capital de novo Brasil?", "Brasília"},
        {"capital da Franca?", "Paris"},
        {"capital do Japao?", "Tóquio"},
        {"quál a capital dos EUA?", "Washington"},
        {"qual a cápital dos EUA?", "Washington"},
        {"qual a capital dós EUA?", "Washington"},
        {"qual capital dos EUA?", "Washington"},
        {"capital, dos EUA?", "Washington"},
        {"capital dos EUA??", "Washington"},
        {"capital dos EUA!!!?", "Washington"},
        {"capital dos EUA? depois", "Washington"}
    };
    Brain *brain = brain_create("Bordas exatas das capitais");
    char resposta[1024];
    unsigned int i = 0;

    TESTE(brain != NULL);
    if (brain == NULL) {
        return;
    }
    brain_learn_text(brain, "Estados Unidos é um país.", 1);
    brain_learn_text(brain, "Washington é uma cidade.", 1);
    brain_learn_text(brain,
                     "A capital dos Estados Unidos é Washington.", 1);
    brain_learn_text(brain, "EUA é sigla de Estados Unidos.", 1);
    brain_learn_text(brain, "Japão é um país.", 1);
    brain_learn_text(brain, "Tóquio é uma cidade.", 1);
    brain_learn_text(brain, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(brain, "Brasil é um país.", 1);
    brain_learn_text(brain, "Brasília é uma cidade.", 1);
    brain_learn_text(brain, "A capital do Brasil é Brasília.", 1);
    brain_learn_text(brain, "França é um país.", 1);
    brain_learn_text(brain, "Paris é uma cidade.", 1);
    brain_learn_text(brain, "A capital da França é Paris.", 1);

    for (i = 0; i < sizeof positivas / sizeof positivas[0]; i++) {
        TESTE(brain_respond(brain, positivas[i].pergunta, resposta,
                            sizeof resposta) == 1);
        TESTE(strcmp(resposta, positivas[i].resposta) == 0);
    }
    for (i = 0; i < sizeof negativas / sizeof negativas[0]; i++) {
        verificar_capital_recusada(brain, negativas[i].pergunta,
                                   negativas[i].resposta_proibida);
    }

    /* A proteção é específica a perguntas quase iguais ao template. */
    (void)brain_respond(brain, "como está o Japão?", resposta,
                        sizeof resposta);
    TESTE(strstr(resposta, "consulta de capital") == NULL);
    brain_destroy(brain);
}

static void aprender_pais_com_capital(Brain *brain, const char *pais,
                                      const char *cidade)
{
    char frase[256];

    if (brain == NULL || pais == NULL || cidade == NULL) {
        return;
    }
    snprintf(frase, sizeof frase, "%s é um país.", pais);
    brain_learn_text(brain, frase, 1);
    snprintf(frase, sizeof frase, "%s é uma cidade.", cidade);
    brain_learn_text(brain, frase, 1);
    snprintf(frase, sizeof frase, "A capital de %s é %s.", pais, cidade);
    brain_learn_text(brain, frase, 1);
}

static void teste_pensar_capitais_tipadas(void)
{
    Brain *japao = brain_create("Pensar capital tipada");
    Brain *eua = brain_create("Pensar alias de país");
    Brain *sem_evidencia = brain_create("Pensar sem evidência");
    Brain *ambiguo = brain_create("Pensar capital ambígua");
    Brain *paris = brain_create("Pensar sujeito City");
    Brain *generico = brain_create("Pensar fluxo genérico");
    char resposta[1024];

    TESTE(japao != NULL && eua != NULL && sem_evidencia != NULL &&
          ambiguo != NULL && paris != NULL && generico != NULL);
    if (japao == NULL || eua == NULL || sem_evidencia == NULL ||
        ambiguo == NULL || paris == NULL || generico == NULL) {
        goto limpeza;
    }

    aprender_pais_com_capital(japao, "Japão", "Tóquio");
    TESTE(dialogue_reasoning_respond(japao, "qual é a capital do Japão?",
                                     resposta, sizeof resposta) == 1);
    TESTE(strstr(resposta, "Tóquio") != NULL);

    aprender_pais_com_capital(eua, "Estados Unidos", "Washington");
    brain_learn_text(eua, "EUA é sigla de Estados Unidos.", 1);
    TESTE(dialogue_reasoning_respond(eua, "capital dos EUA?", resposta,
                                     sizeof resposta) == 1);
    TESTE(strstr(resposta, "Washington") != NULL);

    brain_learn_text(sem_evidencia, "Japão é um país.", 1);
    brain_learn_text(sem_evidencia, "Tóquio é uma cidade.", 1);
    TESTE(dialogue_reasoning_respond(sem_evidencia, "capital do Japão?",
                                     resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "falta um fato de capital") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL);

    brain_learn_text(ambiguo, "Japão é um país.", 1);
    brain_learn_text(ambiguo, "Tóquio é uma cidade.", 1);
    brain_learn_text(ambiguo, "Osaka é uma cidade.", 1);
    brain_learn_text(ambiguo, "A capital do Japão é Tóquio.", 1);
    brain_learn_text(ambiguo, "A capital do Japão é Osaka.", 1);
    TESTE(dialogue_reasoning_respond(ambiguo, "capital do Japão?", resposta,
                                     sizeof resposta) == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL &&
          strstr(resposta, "Osaka") == NULL);

    brain_learn_text(paris, "Paris é uma cidade.", 1);
    brain_learn_text(paris, "Tóquio é uma cidade.", 1);
    brain_learn_text(paris, "A capital de Paris é Tóquio.", 1);
    TESTE(dialogue_reasoning_respond(paris, "capital de Paris?", resposta,
                                     sizeof resposta) == 0);
    TESTE(strstr(resposta, "país") != NULL);
    TESTE(strstr(resposta, "Tóquio") == NULL);

    /* Perguntas fora do template de capital conservam a inferência genérica. */
    TESTE(semmem_add_fact(generico->semmem, "cachorro", "corre", "parque",
                          0.8f) == 1);
    TESTE(dialogue_reasoning_respond(generico,
                                     "onde o cachorro corre no parque?",
                                     resposta, sizeof resposta) == 1);
    TESTE(strstr(resposta, "com base no que sei") != NULL);
    TESTE(strstr(resposta, "cachorro corre parque") != NULL);

limpeza:
    brain_destroy(japao);
    brain_destroy(eua);
    brain_destroy(sem_evidencia);
    brain_destroy(ambiguo);
    brain_destroy(paris);
    brain_destroy(generico);
}

static void teste_alias_sigla_pais_fail_closed(void)
{
    const char *pergunta_eua = "qual a capital dos EUA?";
    AutoFato fatos[2];
    SemanticMemory *cadeia = semmem_create();
    Brain *brain = NULL;
    char resposta[1024];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int n = 0;

    TESTE(cadeia != NULL);
    if (cadeia != NULL) {
        TESTE(semmem_add_fact(cadeia, "primeiro",
                              SEMANTIC_RELATION_COUNTRY_ALIAS, "segundo",
                              0.9f) == 1);
        TESTE(semmem_add_fact(cadeia, "segundo",
                              SEMANTIC_RELATION_COUNTRY_ALIAS, "terceiro",
                              0.9f) == 1);
        TESTE(semmem_relation_is_transitive(
                  SEMANTIC_RELATION_COUNTRY_ALIAS) == 0);
        TESTE(semmem_entails(cadeia, "primeiro",
                             SEMANTIC_RELATION_COUNTRY_ALIAS, "terceiro",
                             &confianca, &profundidade) == 0);
    }

    n = auto_extrair_fatos("EUA é sigla de Estados Unidos.", fatos, 2);
    TESTE(n == 1);
    if (n == 1) {
        TESTE(strcmp(fatos[0].subject, "eua") == 0);
        TESTE(strcmp(fatos[0].relation,
                     SEMANTIC_RELATION_COUNTRY_ALIAS) == 0);
        TESTE(strcmp(fatos[0].object, "estados unidos") == 0);
        TESTE(fatos[0].subject_type == SEMANTIC_ENTITY_UNKNOWN);
    }

    /* Sem uma relação de sigla explícita, a forma curta não usa o país longo. */
    brain = brain_create("Sigla sem vínculo");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    aprender_pais_com_capital(brain, "Estados Unidos", "Washington");
    brain_learn_text(brain, "EUA é uma sigla de Estados Unidos.", 1);
    brain_learn_text(brain, "Dizem que EUA é sigla de Estados Unidos.", 1);
    TESTE(semmem_fact_confidence(brain->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") < 0.0f);
    brain_learn_text(brain, "EUA é sigla de Estados Unidos?", 1);
    TESTE(semmem_fact_confidence(brain->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") < 0.0f);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    brain_learn_text(brain, "EUA não é sigla de Estados Unidos.", 1);
    TESTE(semmem_fact_confidence(brain->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") < 0.0f);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    TESTE(semmem_entity_type(brain->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "declaração explícita") != NULL);
    brain_destroy(brain);
    brain = NULL;

    /* O alias só encaminha para o Country canônico; não cria tipo nem aresta
     * paralela “é”, e fatos de capital iguais sob os dois nomes são coerentes. */
    brain = brain_create("Sigla explícita");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    aprender_pais_com_capital(brain, "Estados Unidos", "Washington");
    brain_learn_text(brain, "EUA é sigla de Estados Unidos.", 1);
    brain_learn_text(brain, "A capital dos EUA é Washington.", 1);
    TESTE(semmem_entity_type(brain->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(brain->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") > 0.0f);
    TESTE(semmem_fact_confidence(brain->semmem, "eua", "é",
                                 "sigla de estados unidos") < 0.0f);
    TESTE(semmem_entails(brain->semmem, "eua", "é", "estados unidos",
                         &confianca, &profundidade) == 0);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital de Estados Unidos é Washington.") == 0);
    brain_destroy(brain);
    brain = NULL;

    /* Um alias com dois destinos não escolhe o primeiro nem o mais recente. */
    brain = brain_create("Alias ambíguo");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    aprender_pais_com_capital(brain, "Estados Unidos", "Washington");
    aprender_pais_com_capital(brain, "Brasil", "Brasília");
    brain_learn_text(brain, "EUA é sigla de Estados Unidos.", 1);
    brain_learn_text(brain, "EUA é sigla de Brasil.", 1);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "Washington") == NULL &&
          strstr(resposta, "Brasília") == NULL);
    brain_destroy(brain);
    brain = NULL;

    /* Destino sem tipo explícito ou explicitamente não-Country falha fechado. */
    brain = brain_create("Destino desconhecido");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    brain_learn_text(brain, "EUA é sigla de Desconhecido.", 1);
    TESTE(semmem_entity_type(brain->semmem, "Desconhecido") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    brain_destroy(brain);
    brain = NULL;

    brain = brain_create("Destino cidade");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    brain_learn_text(brain, "Washington é uma cidade.", 1);
    brain_learn_text(brain, "EUA é sigla de Washington.", 1);
    TESTE(semmem_entity_type(brain->semmem, "Washington") ==
          SEMANTIC_ENTITY_CITY);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    brain_destroy(brain);
    brain = NULL;

    /* A resolução aceita um salto; não segue cadeias nem ciclos de aliases. */
    brain = brain_create("Alias encadeado");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    aprender_pais_com_capital(brain, "Beta", "Berlim");
    aprender_pais_com_capital(brain, "Gama", "Roma");
    brain_learn_text(brain, "Alfa é sigla de Beta.", 1);
    brain_learn_text(brain, "Beta é sigla de Gama.", 1);
    TESTE(brain_respond(brain, "qual a capital de Alfa?", resposta,
                        sizeof resposta) == 0);
    brain_destroy(brain);
    brain = NULL;

    brain = brain_create("Alias cíclico");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    aprender_pais_com_capital(brain, "Aton", "Berlim");
    aprender_pais_com_capital(brain, "Bion", "Roma");
    brain_learn_text(brain, "Aton é sigla de Bion.", 1);
    brain_learn_text(brain, "Bion é sigla de Aton.", 1);
    TESTE(brain_respond(brain, "qual a capital de Aton?", resposta,
                        sizeof resposta) == 0);
    TESTE(strstr(resposta, "Berlim") == NULL &&
          strstr(resposta, "Roma") == NULL);
    brain_destroy(brain);
    brain = NULL;

    /* Capital ensinada sob o alias e sob o canônico precisa concordar. */
    brain = brain_create("Capitais divergentes");
    TESTE(brain != NULL);
    if (brain == NULL) {
        goto limpeza;
    }
    brain_learn_text(brain, "Estados Unidos é um país.", 1);
    brain_learn_text(brain, "EUA é sigla de Estados Unidos.", 1);
    brain_learn_text(brain, "Washington é uma cidade.", 1);
    brain_learn_text(brain, "Nova York é uma cidade.", 1);
    brain_learn_text(brain, "A capital dos Estados Unidos é Washington.", 1);
    brain_learn_text(brain, "A capital dos EUA é Nova York.", 1);
    TESTE(brain_respond(brain, pergunta_eua, resposta, sizeof resposta) == 0);
    TESTE(strstr(resposta, "mais de uma cidade") != NULL);

limpeza:
    brain_destroy(brain);
    semmem_destroy(cadeia);
}

static void teste_corpus_padrao_capitais_tipadas(void)
{
    static const char *cidades[] = {
        "Brasília", "Paris", "Tóquio", "Berlim", "Lisboa", "Madri",
        "Roma", "Washington", "Buenos Aires", "Pequim", "Moscou"
    };
    static const char *paises[] = {
        "Brasil", "França", "Japão", "Alemanha", "Portugal", "Espanha",
        "Itália", "Estados Unidos", "Argentina", "China", "Rússia"
    };
    const char *pergunta_franca = "qual é a capital da França?";
    const char *pergunta_argentina = "qual é a capital da Argentina?";
    const char *pergunta_eua = "qual a capital dos EUA?";
    char dir[1024];
    char resposta[1024];
    Brain *origem = brain_create("Corpus padrão");
    Brain *destino = NULL;
    AutoLearnStats stats;
    size_t i = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_corpus_capitais_tipadas");
    remover_diretorio_teste(dir);
    TESTE(origem != NULL);
    if (origem == NULL) {
        goto limpeza;
    }
    auto_stats_init(&stats);
    TESTE(auto_register_gap(origem, pergunta_franca) == 1);
    TESTE(auto_register_gap(origem, pergunta_argentina) == 1);
    TESTE(auto_learn_file(origem, "data/fatos_mundo.txt", &stats) == 1);
    TESTE(stats.frases_validas > 100);
    TESTE(stats.lacunas_resolvidas == 2);
    TESTE(gaps_count_open(origem->gaps) == 0);
    for (i = 0; i < sizeof cidades / sizeof cidades[0]; i++) {
        TESTE(semmem_entity_type(origem->semmem, cidades[i]) ==
              SEMANTIC_ENTITY_CITY);
    }
    for (i = 0; i < sizeof paises / sizeof paises[0]; i++) {
        TESTE(semmem_entity_type(origem->semmem, paises[i]) ==
              SEMANTIC_ENTITY_COUNTRY);
    }
    TESTE(semmem_entity_type(origem->semmem, "Buenos") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(origem->semmem, "Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(origem->semmem, "Córdoba") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(brain_respond(origem, pergunta_franca, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital da França é Paris.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    TESTE(brain_respond(origem, pergunta_argentina, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital da Argentina é Buenos Aires.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    TESTE(semmem_entity_type(origem->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(origem->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") > 0.0f);
    TESTE(brain_respond(origem, pergunta_eua, resposta, sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital dos Estados Unidos é Washington.") == 0);
    TESTE(brain_save(origem, dir) == 1);

    destino = brain_create("Corpus recarregado");
    TESTE(destino != NULL);
    if (destino == NULL) {
        goto limpeza;
    }
    TESTE(brain_load(destino, dir) == 1);
    for (i = 0; i < sizeof cidades / sizeof cidades[0]; i++) {
        TESTE(semmem_entity_type(destino->semmem, cidades[i]) ==
              SEMANTIC_ENTITY_CITY);
    }
    for (i = 0; i < sizeof paises / sizeof paises[0]; i++) {
        TESTE(semmem_entity_type(destino->semmem, paises[i]) ==
              SEMANTIC_ENTITY_COUNTRY);
    }
    TESTE(semmem_entity_type(destino->semmem, "Buenos") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(destino->semmem, "Aires") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_entity_type(destino->semmem, "Córdoba") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(brain_respond(destino, pergunta_franca, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital da França é Paris.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    TESTE(brain_respond(destino, pergunta_argentina, resposta,
                        sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital da Argentina é Buenos Aires.") == 0);
    TESTE(strstr(resposta, "cidade") == NULL);
    TESTE(semmem_entity_type(destino->semmem, "EUA") ==
          SEMANTIC_ENTITY_UNKNOWN);
    TESTE(semmem_fact_confidence(destino->semmem, "eua",
                                 SEMANTIC_RELATION_COUNTRY_ALIAS,
                                 "estados unidos") > 0.0f);
    TESTE(brain_respond(destino, pergunta_eua, resposta, sizeof resposta) == 1);
    TESTE(strcmp(resposta, "A capital dos Estados Unidos é Washington.") == 0);
    TESTE(auto_register_gap(destino, pergunta_argentina) == 1);
    TESTE(auto_check_gaps_for_text(
              destino, "A capital da Argentina é Buenos Aires.") == 1);
    TESTE(gaps_count_open(destino->gaps) == 0);

limpeza:
    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_aprendizado_adaptativo(void)
{
    char dir[1024];
    char caminho_rede[1100];
    char caminho_bindings[1100];
    Brain *origem = NULL;
    Brain *destino = NULL;
    Brain *legado = NULL;
    Brain *limitado = NULL;
    NeuralNetwork *rede_preservada = NULL;
    Synapse *aresta = NULL;
    FILE *arquivo = NULL;
    unsigned long id_farol = 0;
    unsigned long id_acende = 0;
    unsigned long id_estrada = 0;
    unsigned int bindings_preservados = 0;
    unsigned int outros_neuronios = 0;
    unsigned int outros_sinapses = 0;
    unsigned int neuronios_principais = 0;
    unsigned int neuronios_adaptativos = 0;
    unsigned int sinapses_principais = 0;
    unsigned int sinapses_adaptativas = 0;
    float forca_salva = -1.0f;
    int escrita_ok = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_checkpoint_adaptativo");
    remover_diretorio_teste(dir);
    snprintf(caminho_rede, sizeof caminho_rede,
             "%s/adaptive_network.bin", dir);
    snprintf(caminho_bindings, sizeof caminho_bindings,
             "%s/token_bindings.txt", dir);
    origem = brain_create("Origem adaptativa");
    destino = brain_create("Destino");
    legado = brain_create("Legado");
    limitado = brain_create("Limite");
    TESTE(origem != NULL && destino != NULL && legado != NULL &&
          limitado != NULL);
    if (origem == NULL || destino == NULL || legado == NULL ||
        limitado == NULL) {
        goto limpeza;
    }

    /* brain_save deve drenar experiências aceitas antes de serializar. */
    brain_learn_text(origem, "farol acende estrada", 1);
    TESTE(brain_save(origem, dir) == 1);
    id_farol = brain_binding_id(origem, "farol");
    id_acende = brain_binding_id(origem, "acende");
    id_estrada = brain_binding_id(origem, "estrada");
    TESTE(id_farol != 0 && id_acende != 0 && id_estrada != 0);
    TESTE(origem->learning->binding_count == 3);
    aresta = network_find_synapse(origem->learning->net, id_farol, id_acende);
    TESTE(aresta != NULL);
    if (aresta != NULL) {
        forca_salva = aresta->strength;
    }

    TESTE(brain_load(destino, dir) == 1);
    TESTE(destino->learning->net == destino->adaptive->networks[0]);
    TESTE(destino->learning->binding_count == 3);
    TESTE(brain_binding_id(destino, "farol") == id_farol);
    TESTE(brain_binding_id(destino, "acende") == id_acende);
    aresta = network_find_synapse(destino->learning->net, id_farol, id_acende);
    TESTE(aresta != NULL && aresta->strength == forca_salva);

    /* A rede recarregada continua aprendendo usando os bindings restaurados. */
    learning_engine_stop(destino->learning);
    TESTE(learning_submit_experience(destino->learning, "coruja voa noite",
                                     EXP_FACT, 0.8f, 1) == 1);
    TESTE(learning_apply_pending(destino->learning) == 1);
    TESTE(brain_binding_id(destino, "farol") == id_farol);
    TESTE(brain_binding_id(destino, "coruja") != 0);
    rede_preservada = destino->learning->net;
    bindings_preservados = destino->learning->binding_count;

    /* Par incompleto: a carga falha sem trocar rede ou bindings em uso. */
    TESTE(remove(caminho_bindings) == 0);
    TESTE(brain_load(destino, dir) == 0);
    TESTE(destino->learning->net == rede_preservada);
    TESTE(destino->learning->binding_count == bindings_preservados);
    TESTE(brain_binding_id(destino, "coruja") != 0);

    /* Dois tokens apontando ao mesmo neurônio são associação ambígua. */
    TESTE(brain_save(origem, dir) == 1);
    arquivo = fopen(caminho_bindings, "w");
    if (arquivo != NULL) {
        escrita_ok = fprintf(arquivo, "farol|%lu\nacende|%lu\nestrada|%lu\n",
                             id_farol, id_farol, id_estrada) >= 0;
        if (fclose(arquivo) != 0) {
            escrita_ok = 0;
        }
    }
    TESTE(escrita_ok);
    if (escrita_ok) {
        TESTE(brain_load(destino, dir) == 0);
        TESTE(destino->learning->net == rede_preservada);
        TESTE(destino->learning->binding_count == bindings_preservados);
        TESTE(brain_binding_id(destino, "coruja") != 0);
    }

    /* A rede principal deve caber no orçamento global residual antes de
     * neural_storage_load_limited criar seus vetores. */
    TESTE(brain_save(origem, dir) == 1);
    outros_neuronios = region_total_neurons(limitado->cognitive) +
                       region_total_neurons(limitado->linguistic) +
                       region_total_neurons(limitado->memory_region) +
                       region_total_neurons(limitado->adaptive) -
                       limitado->linguistic->networks[0]->neuron_count -
                       limitado->learning->net->neuron_count;
    neuronios_principais = origem->linguistic->networks[0]->neuron_count;
    TESTE(neuronios_principais > 0u);
    limitado->limits.max_neurons = outros_neuronios +
                                   neuronios_principais - 1u;
    rede_preservada = limitado->learning->net;
    TESTE(brain_load(limitado, dir) == 0);
    TESTE(limitado->learning->net == rede_preservada);
    TESTE(limitado->learning->binding_count == 0);

    /* Com espaço para a rede principal, a adaptativa ainda precisa caber no
     * saldo que sobrou; a falha também não pode trocar a rede em uso. */
    neuronios_adaptativos = origem->learning->net->neuron_count;
    limitado->limits.max_neurons = outros_neuronios +
                                   neuronios_principais +
                                   neuronios_adaptativos - 1u;
    TESTE(brain_load(limitado, dir) == 0);
    TESTE(limitado->learning->net == rede_preservada);
    TESTE(limitado->learning->binding_count == 0);

    /* O mesmo orçamento residual é aplicado às sinapses. */
    outros_sinapses = region_total_synapses(limitado->cognitive) +
                      region_total_synapses(limitado->linguistic) +
                      region_total_synapses(limitado->memory_region) +
                      region_total_synapses(limitado->adaptive) -
                      limitado->linguistic->networks[0]->synapse_count -
                      limitado->learning->net->synapse_count;
    sinapses_principais = origem->linguistic->networks[0]->synapse_count;
    sinapses_adaptativas = origem->learning->net->synapse_count;
    TESTE(sinapses_adaptativas > 0u);
    limitado->limits.max_neurons = 10000u;
    limitado->limits.max_synapses = outros_sinapses +
                                    sinapses_principais +
                                    sinapses_adaptativas - 1u;
    TESTE(brain_load(limitado, dir) == 0);
    TESTE(limitado->learning->net == rede_preservada);
    TESTE(limitado->learning->binding_count == 0);

    /* Checkpoints antigos sem nenhum dos dois arquivos restauram baseline. */
    TESTE(remove(caminho_rede) == 0);
    TESTE(remove(caminho_bindings) == 0);
    TESTE(brain_load(legado, dir) == 1);
    TESTE(legado->learning->net == legado->adaptive->networks[0]);
    TESTE(legado->learning->binding_count == 0);
    TESTE(legado->learning->net->neuron_count == 32);
    TESTE(legado->learning->net->synapse_count == 31);
    TESTE(legado->learning->net->neurons[0].specialization == SPEC_GERAL);

limpeza:
    brain_destroy(origem);
    brain_destroy(destino);
    brain_destroy(legado);
    brain_destroy(limitado);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_nome_json_escapado(void)
{
    char dir[1024];
    const char *nome = "Modelo \"A\" \\ núcleo\nlinha\tfim\001";
    Brain *origem = brain_create(nome);
    Brain *destino = NULL;

    caminho_teste(dir, sizeof dir, "cerebro_teste_nome_json");
    TESTE(origem != NULL);
    if (origem == NULL) {
        remover_diretorio_teste(dir);
        return;
    }
    TESTE(brain_save(origem, dir) == 1);
    brain_destroy(origem);

    destino = brain_create("Destino");
    TESTE(destino != NULL);
    if (destino != NULL) {
        TESTE(brain_load(destino, dir) == 1);
        TESTE(strcmp(destino->name, nome) == 0);
        brain_destroy(destino);
    }
    remover_diretorio_teste(dir);
}

/* ---------- Ciclo completo: aprender, salvar, recarregar e inferir ---------- */
static void teste_checkpoint_inferencia_parte_de(void)
{
    char dir[1024];
    char resposta[1024];
    Brain *origem = brain_create("Origem");
    Brain *carregado = NULL;
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int salvou = 0;
    int carregou = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_checkpoint_inferencia");
    TESTE(origem != NULL);
    if (origem == NULL) {
        return;
    }
    brain_learn_text(origem, "O motor faz parte do carro.", 1);
    brain_learn_text(origem, "O carro faz parte do veículo.", 1);
    TESTE(semmem_fact_confidence(origem->semmem, "motor", "faz parte de",
                                 "carro") > 0.89f);
    TESTE(semmem_fact_confidence(origem->semmem, "carro", "faz parte de",
                                 "veículo") > 0.89f);
    TESTE(semmem_entails(origem->semmem, "motor", "faz parte de",
                         "veículo", &confianca, &profundidade) == 1);
    TESTE(profundidade == 2 && confianca > 0.80f && confianca < 0.82f);
    salvou = brain_save(origem, dir);
    TESTE(salvou == 1);
    brain_destroy(origem);
    if (salvou != 1) {
        remover_diretorio_teste(dir);
        return;
    }

    carregado = brain_create("Destino");
    TESTE(carregado != NULL);
    if (carregado == NULL) {
        remover_diretorio_teste(dir);
        return;
    }
    carregou = brain_load(carregado, dir);
    TESTE(carregou == 1);
    if (carregou == 1) {
        TESTE(semmem_fact_confidence(carregado->semmem, "motor",
                                     "faz parte de", "carro") > 0.89f);
        TESTE(semmem_fact_confidence(carregado->semmem, "carro",
                                     "faz parte de", "veículo") > 0.89f);
        /* A conclusão não foi salva como fato: ela deve ser inferida dos
         * dois elos que sobreviveram ao checkpoint. */
        TESTE(semmem_fact_confidence(carregado->semmem, "motor",
                                     "faz parte de", "veículo") < 0.0f);
        TESTE(semmem_entails(carregado->semmem, "motor", "faz parte de",
                             "veículo", &confianca, &profundidade) == 1);
        TESTE(profundidade == 2 && confianca > 0.80f && confianca < 0.82f);
        TESTE(brain_respond(carregado, "o motor faz parte do veículo?",
                            resposta, sizeof resposta) == 1);
        TESTE(strstr(resposta, "motor faz parte de veículo") != NULL);
        TESTE(strstr(resposta, "2 elos") != NULL);
    }
    brain_destroy(carregado);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_erro_leitura(void)
{
    const char *tmp = getenv("TMPDIR");
    char dir[1024];
    char caminho_fatos[1100];
    char caminho_rede[1100];
    char caminho[1100];
    Brain *origem = NULL;
    Brain *destino = NULL;
    Lexicon *lexico_antes = NULL;
    SemanticMemory *memoria_antes = NULL;
    NeuralNetwork *linguistica_antes = NULL;
    NeuralNetwork *adaptativa_antes = NULL;
    unsigned long tick_antes = 0;
    int fatos_diretorio = 0;

    if (tmp == NULL || tmp[0] == '\0') {
        tmp = ".";
    }
    snprintf(dir, sizeof dir, "%s/model_brain_checkpoint_read_error_%ld",
             tmp, (long)getpid());
    remover_diretorio_teste(dir);
    origem = brain_create("Origem");
    destino = brain_create("Destino");
    TESTE(origem != NULL && destino != NULL);
    if (origem == NULL || destino == NULL) {
        goto limpeza;
    }
    brain_learn_text(origem, "cachorro é animal", 1);
    if (brain_save(origem, dir) != 1) {
        TESTE(0);
        goto limpeza;
    }
    TESTE(1);
    brain_learn_text(destino, "elefante é mamífero", 1);
    tick_antes = destino->tick;

    snprintf(caminho_fatos, sizeof caminho_fatos, "%s/facts.txt", dir);
    TESTE(remove(caminho_fatos) == 0);
    if (mkdir(caminho_fatos, 0700) != 0) {
        TESTE(0);
        goto limpeza;
    }
    fatos_diretorio = 1;
    TESTE(brain_load(destino, dir) == 0);
    TESTE(strcmp(destino->name, "Destino") == 0);
    TESTE(destino->tick == tick_antes);
    TESTE(lexicon_contains(destino->lexicon, "elefante") == 1);
    TESTE(lexicon_contains(destino->lexicon, "cachorro") == 0);
    TESTE(semmem_fact_confidence(destino->semmem, "elefante", "é",
                                 "mamífero") >= 0.0f);
    TESTE(semmem_fact_confidence(destino->semmem, "cachorro", "é",
                                 "animal") < 0.0f);
    TESTE(episodic_count(destino->episodic) == 1);

    TESTE(rmdir(caminho_fatos) == 0);
    fatos_diretorio = 0;
    snprintf(caminho, sizeof caminho, "%s/episodes.txt", dir);
    TESTE(remove(caminho) == 0);
    snprintf(caminho, sizeof caminho, "%s/concepts.txt", dir);
    TESTE(remove(caminho) == 0);
    snprintf(caminho, sizeof caminho, "%s/relations.txt", dir);
    TESTE(remove(caminho) == 0);
    TESTE(brain_load(destino, dir) == 1);
    TESTE(semmem_count(destino->semmem) == 0);
    TESTE(episodic_count(destino->episodic) == 0);

    /* Um payload neural truncado também falha antes do commit e preserva
     * exatamente o estado que já estava ativo no cérebro de destino. */
    brain_learn_text(destino, "girafa é mamífero", 1);
    tick_antes = destino->tick;
    lexico_antes = destino->lexicon;
    memoria_antes = destino->semmem;
    linguistica_antes = destino->linguistic->networks[0];
    adaptativa_antes = destino->learning->net;
    TESTE(lexicon_contains(destino->lexicon, "girafa") == 1);
    TESTE(semmem_fact_confidence(destino->semmem, "girafa", "é",
                                 "mamífero") >= 0.0f);
    snprintf(caminho_rede, sizeof caminho_rede, "%s/networks.bin", dir);
    TESTE(truncar_payload_rede_checkpoint(caminho_rede) == 1);
    TESTE(brain_load(destino, dir) == 0);
    TESTE(strcmp(destino->name, "Origem") == 0);
    TESTE(destino->tick == tick_antes);
    TESTE(destino->lexicon == lexico_antes);
    TESTE(lexicon_contains(destino->lexicon, "girafa") == 1);
    TESTE(destino->semmem == memoria_antes);
    TESTE(semmem_fact_confidence(destino->semmem, "girafa", "é",
                                 "mamífero") >= 0.0f);
    TESTE(destino->linguistic->networks[0] == linguistica_antes);
    TESTE(destino->learning->net == adaptativa_antes);
    TESTE(destino->adaptive->networks[0] == adaptativa_antes);

    /* Regrava o checkpoint válido e torna o primeiro ID não representável
     * por unsigned long de 32 bits. O test_brain usa esse limite simulado. */
    TESTE(brain_save(origem, dir) == 1);
    TESTE(substituir_primeiro_id_v2(caminho_rede,
                                    UINT64_C(4294967296)) == 1);
    TESTE(brain_load(destino, dir) == 0);
    TESTE(strcmp(destino->name, "Origem") == 0);
    TESTE(destino->tick == tick_antes);
    TESTE(destino->lexicon == lexico_antes);
    TESTE(lexicon_contains(destino->lexicon, "girafa") == 1);
    TESTE(destino->semmem == memoria_antes);
    TESTE(semmem_fact_confidence(destino->semmem, "girafa", "é",
                                 "mamífero") >= 0.0f);
    TESTE(destino->linguistic->networks[0] == linguistica_antes);
    TESTE(destino->learning->net == adaptativa_antes);
    TESTE(destino->adaptive->networks[0] == adaptativa_antes);

    /* Um escape Unicode truncado junto ao limite de leitura deve falhar sem
     * acessar além do buffer nem alterar o cérebro já ativo. */
    TESTE(brain_save(origem, dir) == 1);
    snprintf(caminho, sizeof caminho, "%s/brain.json", dir);
    TESTE(escrever_json_escape_truncado(caminho) == 1);
    TESTE(brain_load(destino, dir) == 0);
    TESTE(strcmp(destino->name, "Origem") == 0);
    TESTE(destino->tick == tick_antes);
    TESTE(destino->lexicon == lexico_antes);
    TESTE(lexicon_contains(destino->lexicon, "girafa") == 1);
    TESTE(destino->semmem == memoria_antes);
    TESTE(semmem_fact_confidence(destino->semmem, "girafa", "é",
                                 "mamífero") >= 0.0f);
    TESTE(destino->linguistic->networks[0] == linguistica_antes);
    TESTE(destino->learning->net == adaptativa_antes);
    TESTE(destino->adaptive->networks[0] == adaptativa_antes);

limpeza:
    if (fatos_diretorio) {
        rmdir(caminho_fatos);
    }
    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_confianca_invalida(void)
{
    static const char *valores_invalidos[] = {
        "nan", "inf", "-0.01", "1.01", "texto"
    };
    const char *tmp = getenv("TMPDIR");
    char dir[1024];
    char caminho_fatos[1100];
    Brain *origem = NULL;
    Brain *destino = NULL;
    unsigned int i;

    if (tmp == NULL || tmp[0] == '\0') {
        tmp = ".";
    }
    snprintf(dir, sizeof dir, "%s/model_brain_checkpoint_bad_number_%ld",
             tmp, (long)getpid());
    remover_diretorio_teste(dir);
    origem = brain_create("Origem");
    destino = brain_create("Destino");
    TESTE(origem != NULL && destino != NULL);
    if (origem == NULL || destino == NULL) {
        goto limpeza;
    }
    brain_learn_text(origem, "cachorro é animal", 1);
    brain_learn_text(destino, "elefante é mamífero", 1);
    TESTE(brain_save(origem, dir) == 1);
    snprintf(caminho_fatos, sizeof caminho_fatos, "%s/facts.txt", dir);

    for (i = 0; i < sizeof valores_invalidos / sizeof valores_invalidos[0];
         i++) {
        FILE *arquivo = fopen(caminho_fatos, "w");
        int escrita_ok = 0;

        if (arquivo == NULL) {
            TESTE(0);
            break;
        }
        escrita_ok = fprintf(arquivo, "gato|é|animal|%s\n",
                             valores_invalidos[i]) >= 0;
        if (fclose(arquivo) != 0) {
            escrita_ok = 0;
        }
        TESTE(escrita_ok);
        if (!escrita_ok) {
            break;
        }
        TESTE(brain_load(destino, dir) == 0);
    }

    TESTE(strcmp(destino->name, "Destino") == 0);
    TESTE(semmem_count(destino->semmem) == 1);
    TESTE(semmem_fact_confidence(destino->semmem, "elefante", "é",
                                 "mamífero") >= 0.0f);
    TESTE(semmem_fact_confidence(destino->semmem, "cachorro", "é",
                                 "animal") < 0.0f);

limpeza:
    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_erro_escrita(void)
{
    const char *tmp = getenv("TMPDIR");
    char dir[1024];
    char caminho[1100];
    Brain *origem = NULL;
    Brain *restaurado = NULL;

    if (tmp == NULL || tmp[0] == '\0') {
        tmp = ".";
    }
    snprintf(dir, sizeof dir, "%s/model_brain_checkpoint_error_%ld",
             tmp, (long)getpid());
    remover_diretorio_teste(dir);
    origem = brain_create("Checkpoint original");
    TESTE(origem != NULL);
    if (origem == NULL) {
        goto limpeza;
    }
    brain_learn_text(origem, "cachorro é animal", 1);
    TESTE(brain_save(origem, dir) == 1);

    /* Um destino impedido simula falha de gravação depois que outras
     * partes do checkpoint já poderiam ter sido escritas. */
    brain_learn_text(origem, "gato é felino", 1);
    snprintf(caminho, sizeof caminho, "%s/concepts.txt", dir);
    TESTE(remove(caminho) == 0);
    if (mkdir(caminho, 0700) != 0) {
        TESTE(0);
        goto limpeza;
    }
    TESTE(1);
    TESTE(brain_save(origem, dir) == 0);
    TESTE(rmdir(caminho) == 0);

    restaurado = brain_create("Destino");
    TESTE(restaurado != NULL);
    if (restaurado != NULL) {
        TESTE(brain_load(restaurado, dir) == 1);
        TESTE(strcmp(restaurado->name, "Checkpoint original") == 0);
        TESTE(semmem_count(restaurado->semmem) == 1);
        TESTE(semmem_fact_confidence(restaurado->semmem, "cachorro", "é",
                                     "animal") >= 0.0f);
        TESTE(semmem_fact_confidence(restaurado->semmem, "gato", "é",
                                     "felino") < 0.0f);
        TESTE(lexicon_contains(restaurado->lexicon, "cachorro") == 1);
        TESTE(lexicon_contains(restaurado->lexicon, "gato") == 0);
    }

limpeza:
    brain_destroy(origem);
    brain_destroy(restaurado);
    remover_diretorio_teste(dir);
}

/* ---------- Dialogo completo via dialogue_respond ---------- */

static void teste_dialogo(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;
    unsigned long aprendidos_antes = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "gato é animal", 1);
    learning_engine_stop(b->learning);
    aprendidos_antes = learning_learned_count(b->learning);
    soube = dialogue_respond(b, "o que é o gato?", resposta,
                             sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "animal") != NULL);
    /* A conversa fica no histórico, mas não se finge confirmação do usuário. */
    TESTE(episodic_count(b->episodic) >= 2);
    TESTE(experience_count(b->experiences) >= 2);
    TESTE(experience_feedback_count(b->experiences) == 0);
    TESTE(b->experiences->items[b->experiences->count - 1].kind ==
          EXP_INTERACTION);
    TESTE(b->experiences->items[b->experiences->count - 1].reward == 0.0f);
    TESTE(experience_count(b->learning->pending) == 0);
    TESTE(learning_learned_count(b->learning) == aprendidos_antes);
    /* O metabolismo voltou ao repouso depois da conversa. */
    TESTE(b->metabolism->state == MET_REST);
    /* Entrada vazia: nao sabe responder, mas nao falha. */
    soube = dialogue_respond(b, "", resposta, sizeof resposta);
    TESTE(soube == 0);
    TESTE(resposta[0] != '\0');
    TESTE(experience_feedback_count(b->experiences) == 0);
    TESTE(experience_count(b->learning->pending) == 0);
    brain_destroy(b);
}

/* ---------- Worker real e acesso concorrente ao estado compartilhado ---------- */

static void teste_auto_learn_com_worker(void)
{
    Brain *b = brain_create("Autoaprendizado com worker");
    AutoLearnStats stats;
    char texto[4096];
    size_t usados = 0;
    unsigned int i;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    TESTE(learning_engine_is_running(b->learning) == 1);
    for (i = 0; i < 128u; i++) {
        int escritos = snprintf(texto + usados, sizeof texto - usados,
                                "alfa beta.\n");

        if (escritos < 0 || (size_t)escritos >= sizeof texto - usados) {
            TESTE(0);
            brain_destroy(b);
            return;
        }
        usados += (size_t)escritos;
    }
    auto_stats_init(&stats);
    TESTE(auto_learn_text(b, texto, &stats) == 1);
    TESTE(stats.frases_validas == 128u);
    learning_engine_stop(b->learning);
    TESTE(learning_learned_count(b->learning) > 0u);
    TESTE(assoc_count(b->assoc) > 0u);
    brain_destroy(b);
}

static void teste_worker_concorrente(void)
{
    char dir[1024];
    char resposta[1024];
    Brain *b = brain_create("Teste worker");
    unsigned int i;

    caminho_teste(dir, sizeof dir, "cerebro_teste_concorrencia");
    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    TESTE(learning_engine_is_running(b->learning) == 1);
    for (i = 0; i < 40; i++) {
        brain_learn_text(b, "cachorro é animal", 1);
        if (i % 4 == 0) {
            TESTE(brain_respond(b, "oi", resposta, sizeof resposta) == 1);
        }
        if (i % 10 == 0) {
            TESTE(brain_save(b, dir) == 1);
        }
    }
    learning_engine_stop(b->learning);
    TESTE(learning_engine_is_running(b->learning) == 0);
    TESTE(learning_learned_count(b->learning) >= 40);
    TESTE(experience_count(b->learning->pending) == 0);
    brain_destroy(b);
    remover_diretorio_teste(dir);
}

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t ready;
    unsigned int waiting;
    int start;
} CheckpointStressGate;

typedef struct {
    CheckpointStressGate *gate;
    Brain *brain;
    const char *dir;
    int ok;
} CheckpointStressArgs;

static void checkpoint_stress_wait(CheckpointStressGate *gate)
{
    pthread_mutex_lock(&gate->lock);
    gate->waiting++;
    pthread_cond_broadcast(&gate->ready);
    while (!gate->start) {
        pthread_cond_wait(&gate->ready, &gate->lock);
    }
    pthread_mutex_unlock(&gate->lock);
}

static void *checkpoint_stress_producer(void *argument)
{
    CheckpointStressArgs *args = argument;
    unsigned int i;

    checkpoint_stress_wait(args->gate);
    for (i = 0; i < 32u; i++) {
        brain_learn_text(args->brain, "cachorro é animal", 1);
        brain_tick(args->brain);
    }
    args->ok = 1;
    return NULL;
}

static void *checkpoint_stress_save_load(void *argument)
{
    CheckpointStressArgs *args = argument;
    unsigned int i;

    checkpoint_stress_wait(args->gate);
    args->ok = 1;
    for (i = 0; i < 8u; i++) {
        int salvou = 0;
        int carregou = 0;

        if (i % 2u == 0) {
            salvou = checkpoint_save(args->brain, args->dir);
            carregou = salvou ? checkpoint_load(args->brain, args->dir) : 0;
        } else {
            salvou = brain_save(args->brain, args->dir);
            carregou = salvou ? brain_load(args->brain, args->dir) : 0;
        }
        if (!salvou || !carregou) {
            args->ok = 0;
            break;
        }
    }
    return NULL;
}

static void teste_stress_transacoes_checkpoint(void)
{
    char dir[1024];
    Brain *b = brain_create("Stress transacional");
    CheckpointStressGate gate = {
        PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 0
    };
    CheckpointStressArgs producer;
    CheckpointStressArgs checkpoints;
    pthread_t producer_thread;
    pthread_t checkpoint_thread;
    int producer_created = 0;
    int checkpoint_created = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_stress_checkpoint");
    TESTE(b != NULL);
    if (b == NULL) {
        pthread_cond_destroy(&gate.ready);
        pthread_mutex_destroy(&gate.lock);
        return;
    }
    brain_learn_text(b, "cachorro é animal", 1);
    if (!brain_save(b, dir)) {
        TESTE(0);
        brain_destroy(b);
        remover_diretorio_teste(dir);
        pthread_cond_destroy(&gate.ready);
        pthread_mutex_destroy(&gate.lock);
        return;
    }
    TESTE(1);

    producer.gate = &gate;
    producer.brain = b;
    producer.dir = dir;
    producer.ok = 0;
    checkpoints.gate = &gate;
    checkpoints.brain = b;
    checkpoints.dir = dir;
    checkpoints.ok = 0;
    checkpoint_created = pthread_create(&checkpoint_thread, NULL,
                                        checkpoint_stress_save_load,
                                        &checkpoints) == 0;
    producer_created = pthread_create(&producer_thread, NULL,
                                      checkpoint_stress_producer,
                                      &producer) == 0;
    TESTE(checkpoint_created && producer_created);

    pthread_mutex_lock(&gate.lock);
    if (checkpoint_created && producer_created) {
        while (gate.waiting != 2u) {
            pthread_cond_wait(&gate.ready, &gate.lock);
        }
    }
    gate.start = 1;
    pthread_cond_broadcast(&gate.ready);
    pthread_mutex_unlock(&gate.lock);

    if (checkpoint_created) {
        TESTE(pthread_join(checkpoint_thread, NULL) == 0);
        TESTE(checkpoints.ok == 1);
    }
    if (producer_created) {
        TESTE(pthread_join(producer_thread, NULL) == 0);
        TESTE(producer.ok == 1);
    }
    TESTE(learning_engine_is_running(b->learning) == 1);
    learning_engine_stop(b->learning);
    TESTE(experience_count(b->learning->pending) == 0);
    TESTE(brain_binding_id(b, "cachorro") != 0);

    brain_destroy(b);
    remover_diretorio_teste(dir);
    pthread_cond_destroy(&gate.ready);
    pthread_mutex_destroy(&gate.lock);
}

static int aguardar_lote_destacado(LearningEngine *learning)
{
    const struct timespec pausa = {0, 1000000L};
    unsigned int tentativa;

    for (tentativa = 0; tentativa < 5000u; tentativa++) {
        unsigned int pendentes;

        pthread_mutex_lock(&learning->lock);
        pendentes = learning->pending != NULL
                        ? learning->pending->count
                        : 0;
        pthread_mutex_unlock(&learning->lock);
        if (pendentes == 0) {
            return 1;
        }
        nanosleep(&pausa, NULL);
    }
    return 0;
}

static void teste_load_descarta_lote_em_voo(void)
{
    char dir[1024];
    Brain *origem = brain_create("Origem do fencing");
    Brain *destino = brain_create("Destino do fencing");
    unsigned long aprendidos_antes = 0;
    int destacado = 0;
    int carregou = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_fencing_worker");
    TESTE(origem != NULL && destino != NULL);
    if (origem == NULL || destino == NULL) {
        brain_destroy(origem);
        brain_destroy(destino);
        remover_diretorio_teste(dir);
        return;
    }
    brain_learn_text(origem, "cachorro é animal", 1);
    TESTE(brain_save(origem, dir) == 1);
    aprendidos_antes = learning_learned_count(destino->learning);

    /* Segura o lock de modelo para que o worker destaque o lote e fique
     * bloqueado antes da comparação de geração. Chama o corpo interno locked
     * para fixar o mesmo interleaving coberto pela API pública. */
    pthread_mutex_lock(&destino->lock);
    TESTE(learning_submit_experience(destino->learning, "fantasma obsoleto",
                                     EXP_FACT, 0.9f, 1) == 1);
    destacado = aguardar_lote_destacado(destino->learning);
    TESTE(destacado == 1);
    if (destacado) {
        carregou = checkpoint_load_locked(destino, dir);
    }
    pthread_mutex_unlock(&destino->lock);
    TESTE(carregou == 1);

    if (destacado && carregou) {
        learning_engine_stop(destino->learning);
        TESTE(learning_learned_count(destino->learning) == aprendidos_antes);
        TESTE(brain_binding_id(destino, "fantasma") == 0);
        TESTE(learning_submit_experience(destino->learning, "coelho respira",
                                         EXP_FACT, 0.8f, 2) == 1);
        TESTE(learning_apply_pending(destino->learning) == 1);
        TESTE(brain_binding_id(destino, "coelho") != 0);
        TESTE(learning_learned_count(destino->learning) ==
              aprendidos_antes + 1u);
    }

    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

static void teste_checkpoint_load_publico_descarta_pendentes(void)
{
    char dir[1024];
    Brain *origem = brain_create("Origem das pendências");
    Brain *destino = brain_create("Destino das pendências");
    unsigned long aprendidos_antes = 0;
    unsigned int pendentes = 0;
    int salvo = 0;

    caminho_teste(dir, sizeof dir, "cerebro_teste_load_pendencias");
    TESTE(origem != NULL && destino != NULL);
    if (origem == NULL || destino == NULL) {
        brain_destroy(origem);
        brain_destroy(destino);
        remover_diretorio_teste(dir);
        return;
    }
    brain_learn_text(origem, "cachorro é animal", 1);
    salvo = brain_save(origem, dir);
    TESTE(salvo == 1);
    if (!salvo) {
        brain_destroy(origem);
        brain_destroy(destino);
        remover_diretorio_teste(dir);
        return;
    }

    /* Com o worker parado, a experiência fica comprovadamente na fila até
     * checkpoint_load() executar sua fronteira pública de substituição. */
    learning_engine_stop(destino->learning);
    TESTE(learning_engine_is_running(destino->learning) == 0);
    aprendidos_antes = learning_learned_count(destino->learning);
    TESTE(learning_submit_experience(destino->learning,
                                     "obsoleto pendente", EXP_FACT,
                                     0.9f, 1) == 1);
    pthread_mutex_lock(&destino->learning->lock);
    pendentes = experience_count(destino->learning->pending);
    pthread_mutex_unlock(&destino->learning->lock);
    TESTE(pendentes == 1u);

    TESTE(checkpoint_load(destino, dir) == 1);
    pthread_mutex_lock(&destino->learning->lock);
    pendentes = experience_count(destino->learning->pending);
    pthread_mutex_unlock(&destino->learning->lock);
    TESTE(pendentes == 0u);
    TESTE(learning_learned_count(destino->learning) == aprendidos_antes);
    TESTE(brain_binding_id(destino, "obsoleto") == 0);

    /* Submissões posteriores pertencem à geração carregada e ainda aprendem. */
    TESTE(learning_submit_experience(destino->learning, "coelho respira",
                                     EXP_FACT, 0.8f, 2) == 1);
    TESTE(learning_apply_pending(destino->learning) == 1);
    TESTE(brain_binding_id(destino, "coelho") != 0);
    TESTE(learning_learned_count(destino->learning) ==
          aprendidos_antes + 1u);

    brain_destroy(origem);
    brain_destroy(destino);
    remover_diretorio_teste(dir);
}

/* ---------- Ciclo de pensamento duplo: pensamento interno ---------- */

static void teste_pensamento_duplo(void)
{
    InternalThought *it = internal_create();
    int notas = 0;

    TESTE(it != NULL);
    if (it == NULL) {
        return;
    }
    /* Sem contexto conhecido: detecta conhecimento ausente. */
    notas = internal_process(it, "o que é o cachorro?", "");
    TESTE(notas >= 1);
    TESTE(it->missing_knowledge == 1);
    TESTE(it->found_contradiction == 0);
    /* Com contexto conhecido: associa e nao falta conhecimento. */
    notas = internal_process(it, "o que é o cachorro?",
                             "cachorro é animal.");
    TESTE(notas >= 2);
    TESTE(it->missing_knowledge == 0);
    TESTE(internal_note(it, 0) != NULL);
    /* Contradicao: nega algo presente no contexto. */
    notas = internal_process(it, "o cachorro não é animal",
                             "cachorro é animal.");
    TESTE(notas >= 1);
    TESTE(it->found_contradiction == 1);
    internal_destroy(it);
}

int main(void)
{
    teste_criar_destruir();
    teste_extrair_fato_argumentos();
    teste_aprender_responder();
    teste_negacao_nao_vira_fato();
    teste_aprender_relacoes_semanticas();
    teste_pergunta_sem_conhecimento();
    teste_tick();
    teste_checkpoint();
    teste_checkpoint_tipo_entidade_legado();
    teste_ciclo_capital_tipado_checkpoint_legado();
    teste_dialogo_capital_ambiguo_cidades_tipadas();
    teste_dialogo_capital_curto_exige_evidencia();
    teste_dialogo_capital_contracoes_plurais();
    teste_dialogo_capital_eliptico_contracoes();
    teste_fronteiras_alias_e_templates_capital();
    teste_pensar_capitais_tipadas();
    teste_alias_sigla_pais_fail_closed();
    teste_corpus_padrao_capitais_tipadas();
    teste_checkpoint_aprendizado_adaptativo();
    teste_checkpoint_nome_json_escapado();
    teste_checkpoint_inferencia_parte_de();
    teste_checkpoint_erro_leitura();
    teste_checkpoint_confianca_invalida();
    teste_checkpoint_erro_escrita();
    teste_dialogo();
    teste_auto_learn_com_worker();
    teste_worker_concorrente();
    teste_stress_transacoes_checkpoint();
    teste_load_descarta_lote_em_voo();
    teste_checkpoint_load_publico_descarta_pendentes();
    teste_pensamento_duplo();
    printf("\ncérebro (integração): %u passaram, %u falharam\n",
           testes_passaram, testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
