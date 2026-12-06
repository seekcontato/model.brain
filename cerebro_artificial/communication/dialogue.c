/* dialogue.c - Dialogo: o ciclo completo de uma conversa (Etapa 10).
 * ENTRADA -> metabolismo (conversacao) -> memoria -> pensamento
 * interno -> pensamento verbal -> autocorrecao -> RESPOSTA, com
 * aprendizado em segundo plano e volta ao repouso.
 * O cerebro tem a personalidade de um assistente formal, como JARVIS:
 * trata o usuario por "Senhor" nas respostas geradas aqui.
 * Em pt-BR. */
#include "communication/dialogue.h"

#include "core/brain.h"
#include "cognition/internal_thought.h"
#include "cognition/self_correction.h"
#include "cognition/verbal_thought.h"
#include "language/semantic_network.h"
#include "learning/autonomous_learning.h"
#include "learning/continuous_learning.h"
#include "learning/experience.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "metabolism/cognitive_metabolism.h"

#include <stdio.h>
#include <string.h>

#define CONTEXTO_TAMANHO 2048
#define RESPOSTA_TAMANHO 1024

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8, que tem o bit alto ligado). */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Extrai as palavras da entrada (minusculas) para palavras[][64].
 * Devolve a quantidade extraida. */
static int extrair_palavras(const char *texto, char palavras[][64],
                            int max_palavras)
{
    int total = 0;
    const char *p = texto;

    if (texto == NULL) {
        return 0;
    }
    while (*p != '\0' && total < max_palavras) {
        char buf[64];
        size_t n = 0;

        while (*p != '\0' && !eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p) &&
               n + 1 < sizeof buf) {
            char c = *p;

            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            buf[n++] = c;
            p++;
        }
        while (*p != '\0' && eh_letra_palavra((unsigned char)*p)) {
            p++;
        }
        buf[n] = '\0';
        if (n > 0) {
            snprintf(palavras[total], 64, "%s", buf);
            total++;
        }
    }
    return total;
}

/* Anexa src ao fim de dst sem estourar o buffer. */
static void anexar(char *dst, size_t dst_size, const char *src)
{
    size_t usado = strlen(dst);
    size_t livre = 0;
    size_t n = 0;

    if (usado + 1 >= dst_size) {
        return;
    }
    livre = dst_size - usado - 1;
    n = strlen(src);
    if (n > livre) {
        n = livre;
    }
    memcpy(dst + usado, src, n);
    dst[usado + n] = '\0';
}

/* Monta o contexto das memorias para a entrada: fatos semanticos,
 * conceitos relacionados e episodios de aprendizado que mencionam
 * alguma palavra da entrada. So entra no contexto o que combina com
 * a entrada: episodios sem relacao nao viram "conhecimento".
 * Devolve 1 se encontrou algum contexto, 0 se nao sabe nada sobre
 * a entrada. */
static int montar_contexto(Brain *brain, const char *input, char *contexto,
                           size_t contexto_tamanho)
{
    char palavras[32][64];
    int n_palavras = 0;
    int i = 0;
    int j = 0;

    contexto[0] = '\0';
    n_palavras = extrair_palavras(input, palavras, 32);
    for (i = 0; i < n_palavras; i++) {
        char relacionados[8][64];
        char objeto[64];
        char episodios[4][256];
        int n_rel = 0;
        int n_ep = 0;

        if (strlen(palavras[i]) < 3) {
            continue;
        }
        /* Fatos: "X é Y", "X são Y" e "X de Y". */
        {
            static const char *relacoes[] = { "é", "são", "de", NULL };
            int r = 0;

            for (r = 0; relacoes[r] != NULL; r++) {
                if (semmem_query(brain->semmem, palavras[i], relacoes[r],
                                 objeto, (int)sizeof objeto)) {
                    char pedaco[160];

                    snprintf(pedaco, sizeof pedaco, "%.60s %s %.60s. ",
                             palavras[i], relacoes[r], objeto);
                    anexar(contexto, contexto_tamanho, pedaco);
                }
            }
        }
        /* Conceitos relacionados na rede semantica. */
        n_rel = semnet_related(brain->semnet, palavras[i], relacionados, 8);
        for (j = 0; j < n_rel; j++) {
            char pedaco[160];

            snprintf(pedaco, sizeof pedaco, "%.60s relacionado a %.60s. ",
                     palavras[i], relacionados[j]);
            anexar(contexto, contexto_tamanho, pedaco);
        }
        /* Episodios de aprendizado que mencionam a palavra. */
        n_ep = episodic_search(brain->episodic, palavras[i], episodios, 4);
        for (j = 0; j < n_ep; j++) {
            char pedaco[300];

            if (strncmp(episodios[j], "Aprendeu:", 9) != 0) {
                continue; /* so episodios de aprendizado viram contexto */
            }
            snprintf(pedaco, sizeof pedaco, "Lembrança: %.280s ",
                     episodios[j]);
            anexar(contexto, contexto_tamanho, pedaco);
        }
    }
    return contexto[0] != '\0' ? 1 : 0;
}

/* Processa uma entrada do usuario e escreve a resposta em out.
 * Devolve 1 se respondeu, 0 se nao soube responder. */
int dialogue_respond(Brain *brain, const char *input, char *out,
                     size_t out_size)
{
    char contexto[CONTEXTO_TAMANHO];
    char rascunho[RESPOSTA_TAMANHO];
    char corrigida[RESPOSTA_TAMANHO];
    char episodio[512];
    float complexidade = 0.0f;
    unsigned int profundidade = 1;
    float confianca = 0.2f;
    int problemas = ISSUE_NONE;
    int sabia = 0;

    if (brain == NULL || input == NULL || out == NULL || out_size == 0) {
        return 0;
    }
    out[0] = '\0';

    /* (1) Metabolismo: estado de conversacao e profundidade adaptativa
     * pela complexidade (tamanho da entrada). */
    complexidade = (float)strlen(input) / 100.0f;
    if (complexidade > 1.0f) {
        complexidade = 1.0f;
    }
    metabolism_set_state(brain->metabolism, MET_CONVERSATION);
    profundidade = metabolism_adaptive_depth(brain->metabolism, complexidade);
    brain->cognitive_state.complexity = complexidade;
    brain->cognitive_state.reasoning_depth = profundidade;

    /* (2) Pensamento interno, com o contexto das memorias. */
    sabia = montar_contexto(brain, input, contexto, sizeof contexto);
    internal_process(brain->internal, input, contexto);
    brain->cognitive_state.internal_thought_active = 1;
    brain->cognitive_state.uncertainty =
        brain->internal->missing_knowledge ? 0.9f : 0.3f;
    confianca = sabia ? 0.8f : 0.2f;

    /* (3) Pensamento verbal, com o contexto recuperado. */
    rascunho[0] = '\0';
    if (sabia) {
        if (!verbal_formulate(brain->verbal, input, contexto, rascunho,
                              sizeof rascunho)) {
            rascunho[0] = '\0';
        }
    }

    /* (4) Autocorrecao: detecta problemas e corrige antes de responder. */
    problemas = self_correction_check(rascunho, input, confianca);
    if (problemas != ISSUE_NONE && rascunho[0] != '\0') {
        if (self_correction_fix(rascunho, confianca, corrigida,
                                sizeof corrigida) &&
            corrigida[0] != '\0') {
            snprintf(rascunho, sizeof rascunho, "%s", corrigida);
        }
    }

    /* (5) Sem resposta formulada: admite que nao sabe, com formalidade. */
    if (rascunho[0] == '\0') {
        snprintf(rascunho, sizeof rascunho,
                 "Não sei responder isso ainda, Senhor.");
        sabia = 0;
    }
    snprintf(out, out_size, "%s", rascunho);

    /* (6) Registra a interacao como episodio e submete a experiencia
     * ao motor de aprendizado (feedback da conversa). */
    snprintf(episodio, sizeof episodio,
             "Usuário: %.200s | Resposta: %.200s", input, rascunho);
    episodic_add(brain->episodic, episodio, brain->tick, 0.5f);
    experience_add(brain->experiences, input, EXP_FEEDBACK, 0.5f,
                   brain->tick);
    learning_submit_experience(brain->learning, input, EXP_FEEDBACK, 0.5f,
                               brain->tick);

    /* (7) Curiosidade funcional: se nao soube responder uma pergunta,
     * registra a pergunta como lacuna de conhecimento (com uma
     * intencao de aprendizado). A lacuna e resolvida quando um texto
     * lido depois trouxer a resposta. */
    if (!sabia) {
        auto_register_gap(brain, input);
    }

    /* (8) Metabolismo de volta ao repouso. */
    metabolism_set_state(brain->metabolism, MET_REST);
    metabolism_recover(brain->metabolism, 0.1f);
    brain->cognitive_state.verbal_thought_active = 1;
    return sabia;
}
