/* test_brain.c - Testes da Etapa 10: integracao do cerebro.
 * Cobre brain_create/destroy, brain_learn_text + brain_respond,
 * pergunta sem conhecimento, brain_tick, brain_save/brain_load,
 * dialogue_respond e o ciclo de pensamento duplo (internal_process).
 * Usa assert e imprime quantos testes passaram.
 * Em pt-BR. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cognition/internal_thought.h"
#include "communication/dialogue.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "learning/experience.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "security/limits.h"
#include "security/permissions.h"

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
    unsigned long antes = 0;
    int i = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    antes = b->tick;
    brain_tick(b);
    TESTE(b->tick == antes + 1);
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
        "networks.bin", "vocabulary.txt", "facts.txt", "episodes.txt",
        "concepts.txt", "relations.txt", "brain.json", NULL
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

/* ---------- Checkpoint: salvar, destruir, carregar ---------- */

static void teste_checkpoint(void)
{
    char dir[1024];
    char inexistente[1024];
    Brain *b = brain_create("Teste");
    Brain *b2 = NULL;
    unsigned long tick_salvo = 0;
    unsigned int neuronios_antes = 0;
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
    neuronios_antes = region_total_neurons(b->linguistic);
    TESTE(brain_save(b, dir) == 1);
    brain_destroy(b);

    b2 = brain_create("Outro");
    TESTE(b2 != NULL);
    if (b2 == NULL) {
        return;
    }
    TESTE(brain_load(b2, dir) == 1);
    /* O lexico voltou. */
    TESTE(lexicon_contains(b2->lexicon, "cachorro") == 1);
    TESTE(lexicon_contains(b2->lexicon, "gato") == 1);
    TESTE(lexicon_contains(b2->lexicon, "animal") == 1);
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

/* ---------- Dialogo completo via dialogue_respond ---------- */

static void teste_dialogo(void)
{
    Brain *b = brain_create("Teste");
    char resposta[1024];
    int soube = 0;

    TESTE(b != NULL);
    if (b == NULL) {
        return;
    }
    brain_learn_text(b, "gato é animal", 1);
    soube = dialogue_respond(b, "o que é o gato?", resposta,
                             sizeof resposta);
    TESTE(soube == 1);
    TESTE(strstr(resposta, "animal") != NULL);
    /* A interacao foi registrada como episodio e experiencia. */
    TESTE(episodic_count(b->episodic) >= 2);
    TESTE(experience_count(b->experiences) >= 2);
    /* O metabolismo voltou ao repouso depois da conversa. */
    TESTE(b->metabolism->state == MET_REST);
    /* Entrada vazia: nao sabe responder, mas nao falha. */
    soube = dialogue_respond(b, "", resposta, sizeof resposta);
    TESTE(soube == 0);
    TESTE(resposta[0] != '\0');
    brain_destroy(b);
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
    teste_aprender_responder();
    teste_pergunta_sem_conhecimento();
    teste_tick();
    teste_checkpoint();
    teste_dialogo();
    teste_pensamento_duplo();
    printf("\ncérebro (integração): %u passaram, %u falharam\n",
           testes_passaram, testes_total - testes_passaram);
    return testes_passaram == testes_total ? 0 : 1;
}
