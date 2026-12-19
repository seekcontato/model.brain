/* test_dialogue_dataset.c - Dataset conversacional separado de fatos. */
#include <stdio.h>
#include <string.h>

#include "communication/dialogue_dataset.h"
#include "communication/dialogue.h"
#include "core/brain.h"

static unsigned int testes_passaram = 0;
static unsigned int testes_total = 0;

#define TESTE(cond) do { \
    testes_total++; \
    if (cond) { \
        testes_passaram++; \
    } else { \
        printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); \
    } \
} while (0)

int main(void)
{
    Brain *brain = brain_create("Teste de conversas");
    char saudacao_1[1024];
    char saudacao_2[1024];
    char saudacao_3[1024];
    char detalhada[1024];
    char correcao[1024];
    char curta[1024];
    char nada[1024];
    char incerta[1024];
    char sugestao[1024];
    char sugestao_2[1024];
    unsigned int carregadas = 0;
    unsigned int fatos_antes = 0;
    unsigned int episodios_antes = 0;
    int soube = 0;

    TESTE(brain != NULL);
    if (brain == NULL) {
        return 1;
    }
    fatos_antes = brain->semmem->count;
    episodios_antes = brain->episodic->count;
    TESTE(brain_dialogue_dataset_load_file(
              brain, "data/dataset_contexto_conversacional.tsv",
              &carregadas) == 1);
    TESTE(carregadas == 96);
    TESTE(brain->semmem->count == fatos_antes);
    TESTE(brain->episodic->count == episodios_antes);
    TESTE(dialogue_dataset_count(brain->dialogue_dataset) == carregadas);

    soube = brain_respond(brain, "Oi", saudacao_1, sizeof saudacao_1);
    TESTE(soube == 1);
    soube = brain_respond(brain, "oi!", saudacao_2, sizeof saudacao_2);
    TESTE(soube == 1);
    TESTE(strcmp(saudacao_1, saudacao_2) != 0);
    TESTE(strstr(saudacao_1, "Oi!") != NULL ||
          strstr(saudacao_1, "Olá!") != NULL ||
          strstr(saudacao_1, "E aí!") != NULL ||
          strstr(saudacao_1, "Opa,") != NULL);
    soube = brain_respond(brain, "Fala aí!", saudacao_3,
                          sizeof saudacao_3);
    TESTE(soube == 1);
    TESTE(strcmp(saudacao_2, saudacao_3) != 0);
    soube = brain_respond(brain, "Bom dia, tudo bem?", saudacao_3,
                          sizeof saudacao_3);
    TESTE(soube == 1);
    TESTE(strstr(saudacao_3, "Bom dia") != NULL);

    soube = dialogue_reasoning_respond(
        brain, "Pode explicar com mais contexto?", detalhada,
        sizeof detalhada);
    TESTE(soube == 1);
    TESTE(strlen(detalhada) >= 100);
    TESTE(strstr(detalhada, "contexto") != NULL ||
          strstr(detalhada, "ideia") != NULL);

    soube = dialogue_reasoning_respond(brain, "Não entendi.", correcao,
                                       sizeof correcao);
    TESTE(soube == 1);
    TESTE(strstr(correcao, "reformular") != NULL ||
          strstr(correcao, "simplificar") != NULL ||
          strstr(correcao, "diretas") != NULL);
    soube = dialogue_reasoning_respond(
        brain, "Não foi isso que perguntei.", correcao, sizeof correcao);
    TESTE(soube == 1);
    TESTE(strstr(correcao, "pergunta original") != NULL ||
          strstr(correcao, "revisar o contexto") != NULL);
    soube = dialogue_reasoning_respond(brain, "Pode resumir?", curta,
                                       sizeof curta);
    TESTE(soube == 1);
    TESTE(strstr(curta, "ideia principal") != NULL ||
          strstr(curta, "mais direto") != NULL);
    soube = brain_respond(brain, "nada", nada, sizeof nada);
    TESTE(soube == 1);
    TESTE(strstr(nada, "Tudo bem") != NULL ||
          strstr(nada, "Sem problema") != NULL ||
          strstr(nada, "Sem pressão") != NULL);
    soube = brain_respond(brain, "bem sei lá", incerta, sizeof incerta);
    TESTE(soube == 1);
    TESTE(strstr(incerta, "assunto") != NULL ||
          strstr(incerta, "ideia") != NULL ||
          strstr(incerta, "tema") != NULL);
    soube = brain_respond(brain, "tipo oq?", sugestao, sizeof sugestao);
    TESTE(soube == 1);
    TESTE(strstr(sugestao, "música") != NULL ||
          strstr(sugestao, "tema") != NULL);
    soube = brain_respond(brain, "tipo o que?", sugestao_2,
                          sizeof sugestao_2);
    TESTE(soube == 1);
    TESTE(strcmp(sugestao, sugestao_2) != 0);
    TESTE(brain->semmem->count == fatos_antes);

    /* Falha ao recarregar um caminho inexistente preserva o conjunto ativo. */
    TESTE(brain_dialogue_dataset_load_file(
              brain, "data/arquivo_de_dialogos_que_nao_existe.tsv",
              &carregadas) == 0);
    TESTE(dialogue_dataset_count(brain->dialogue_dataset) == 96);

    brain_destroy(brain);
    printf("test_dialogue_dataset: %u/%u passaram.\n",
           testes_passaram, testes_total);
    return testes_passaram == testes_total ? 0 : 1;
}
