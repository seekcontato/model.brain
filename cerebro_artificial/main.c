/* main.c - Chat de terminal do Cerebro Neural Artificial (Etapa 10).
 * Uso: ./cerebro [--carregar <dir>]
 * Comandos: /sair, /status, /memoria, /salvar <dir>, /aprender <texto>,
 * /pensar <pergunta>. EOF (Ctrl+D) encerra como /sair.
 * Em pt-BR. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cognition/reasoning.h"
#include "communication/input.h"
#include "communication/output.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"

/* Conhecimento inicial ensinado quando o cerebro nasce sem vocabulario. */
static void ensinar_conhecimento_inicial(Brain *brain)
{
    static const char *licoes[] = {
        "cachorro é animal",
        "gato é animal",
        "o céu é azul",
        "eu gosto de aprender",
        NULL
    };
    int i = 0;

    for (i = 0; licoes[i] != NULL; i++) {
        brain_learn_text(brain, licoes[i], 1);
    }
}

/* Monta a lista de fatos conhecidos ("sujeito relacao objeto. ..."). */
static void montar_fatos(Brain *brain, char *fatos, size_t fatos_tamanho)
{
    unsigned int i = 0;

    fatos[0] = '\0';
    if (brain->semmem == NULL) {
        return;
    }
    for (i = 0; i < brain->semmem->count; i++) {
        const Fact *fato = &brain->semmem->facts[i];
        char pedaco[192];
        size_t usado = strlen(fatos);

        snprintf(pedaco, sizeof pedaco, "%s %s %s. ", fato->subject,
                 fato->relation, fato->object);
        if (usado + strlen(pedaco) + 1 < fatos_tamanho) {
            strcat(fatos, pedaco);
        }
    }
}

/* Mostra os episodios mais recentes da memoria. */
static void mostrar_memoria(Brain *brain)
{
    char episodios[5][256];
    int n = 0;
    int i = 0;

    n = episodic_recall_recent(brain->episodic, episodios, 5);
    if (n == 0) {
        output_print_status("Nenhum episódio registrado ainda.");
        return;
    }
    output_print_status("Episódios recentes:");
    for (i = 0; i < n; i++) {
        printf("  - %s\n", episodios[i]);
    }
    printf("  fatos conhecidos: %u\n", semmem_count(brain->semmem));
    fflush(stdout);
}

/* /pensar: resolve a pergunta com raciocinio sobre os fatos conhecidos. */
static void comando_pensar(Brain *brain, const char *pergunta)
{
    char fatos[2048];
    char conclusao[1024];
    float confianca = 0.0f;
    int sabe = 0;

    montar_fatos(brain, fatos, sizeof fatos);
    if (!reasoning_solve(pergunta, fatos, conclusao, (int)sizeof conclusao,
                         &confianca, &sabe) ||
        !sabe) {
        output_print("Não sei responder isso ainda, Senhor.");
        return;
    }
    printf("Cérebro: Senhor, com base no que sei (confiança %.0f%%): %s\n",
           (double)(confianca * 100.0f), conclusao);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    const char *dir_carregar = NULL;
    Brain *brain = NULL;
    char linha[1024];
    char resposta[1024];
    int i = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--carregar") == 0 && i + 1 < argc) {
            dir_carregar = argv[++i];
        } else if (strcmp(argv[i], "--ajuda") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            printf("Uso: %s [--carregar <dir>]\n", argv[0]);
            return 0;
        } else {
            printf("Uso: %s [--carregar <dir>]\n", argv[0]);
            return 1;
        }
    }

    brain = brain_create("Cérebro Neural");
    if (brain == NULL) {
        fprintf(stderr, "Erro: não foi possível criar o cérebro.\n");
        return 1;
    }
    if (dir_carregar != NULL) {
        if (brain_load(brain, dir_carregar)) {
            printf("[sistema] Checkpoint carregado de \"%s\".\n",
                   dir_carregar);
        } else {
            printf("[sistema] Não foi possível carregar o checkpoint de "
                   "\"%s\"; começando do zero.\n",
                   dir_carregar);
        }
    }
    if (lexicon_count(brain->lexicon) == 0) {
        ensinar_conhecimento_inicial(brain);
    }

    printf("Olá, Senhor. Sou o %s, pronto para conversar e aprender.\n",
           brain->name);
    printf("Comandos: /sair, /status, /memoria, /salvar <dir>,\n"
           "          /aprender <texto>, /pensar <pergunta>\n");
    fflush(stdout);

    while (1) {
        printf("Você: ");
        fflush(stdout);
        if (!input_read_line(linha, sizeof linha)) {
            break; /* EOF (Ctrl+D) encerra como /sair */
        }
        if (linha[0] == '\0') {
            continue;
        }
        if (strcmp(linha, "/sair") == 0) {
            break;
        } else if (strcmp(linha, "/status") == 0) {
            brain_stats(brain);
        } else if (strcmp(linha, "/memoria") == 0) {
            mostrar_memoria(brain);
        } else if (strncmp(linha, "/salvar ", 8) == 0) {
            const char *dir = linha + 8;

            if (dir[0] == '\0') {
                output_print_status("Uso: /salvar <dir>");
            } else if (brain_save(brain, dir)) {
                printf("[sistema] Checkpoint salvo em \"%s\".\n", dir);
                fflush(stdout);
            } else {
                output_print_status("Falha ao salvar o checkpoint.");
            }
        } else if (strncmp(linha, "/aprender ", 10) == 0) {
            const char *texto = linha + 10;

            if (texto[0] == '\0') {
                output_print_status("Uso: /aprender <texto>");
            } else {
                brain_learn_text(brain, texto, 1);
                output_print("Aprendido, Senhor. Vou guardar isso na "
                             "memória.");
            }
        } else if (strncmp(linha, "/pensar ", 8) == 0) {
            const char *pergunta = linha + 8;

            if (pergunta[0] == '\0') {
                output_print_status("Uso: /pensar <pergunta>");
            } else {
                comando_pensar(brain, pergunta);
            }
        } else {
            if (brain_respond(brain, linha, resposta, sizeof resposta)) {
                output_print(resposta);
            } else {
                output_print(resposta);
            }
            brain_tick(brain);
        }
    }

    output_print_status("Até logo, Senhor.");
    brain_destroy(brain);
    return 0;
}
