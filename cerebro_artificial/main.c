/* main.c - Chat de terminal do Cerebro Neural Artificial (Etapa 10).
 * Uso: ./cerebro [--carregar <dir>] [--ler <arquivo.txt>]
 *        [--auto <pasta> [checkpoint]]
 *        [--treinar <arquivo.txt> [epocas] [frases_por_etapa] [dir]
 *          [max_etapas]] [--retomar <dir_treino> [max_etapas]]
 * Comandos: /sair, /status, /memoria, /salvar <dir>, /aprender <texto>,
 * /pensar <pergunta>, /ler <arquivo.txt>, /conversas <arquivo.tsv>, /lacunas,
 * /auto <pasta> [checkpoint],
 * /treinar <arquivo.txt> [epocas] [frases_por_etapa] [dir] [max_etapas],
 * /retomar <dir_treino> [max_etapas]. EOF (Ctrl+D) encerra como /sair.
 * Em pt-BR. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "communication/input.h"
#include "communication/output.h"
#include "communication/dialogue.h"
#include "communication/dialogue_dataset.h"
#include "core/brain.h"
#include "language/lexical_network.h"
#include "learning/autonomous_learning.h"
#include "learning/training.h"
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

/* Mostra o resumo de uma leitura autonoma (/ler, --ler, --auto). */
static void mostrar_resultado_leitura(const char *origem,
                                      const AutoLearnStats *stats)
{
    printf("[leitura] %s: %u frases aprendidas, %u palavras novas, "
           "%u fatos novos, %u episódios, %u associações, "
           "%u lacunas resolvidas.\n",
           origem, stats->frases_validas, stats->palavras_novas,
           stats->fatos_novos, stats->episodios_novos,
           stats->associacoes_novas, stats->lacunas_resolvidas);
    if (stats->parou_por_limite) {
        printf("[leitura] Parei por limite de segurança: %s\n",
               stats->motivo_limite);
    }
    fflush(stdout);
}

/* Mostra as lacunas de conhecimento abertas (comando /lacunas). */
static void mostrar_lacunas(Brain *brain)
{
    output_print_status("Lacunas de conhecimento (perguntas sem resposta):");
    auto_listar_lacunas(brain);
}

/* Classifica os argumentos opcionais do /treinar: numeros vao para
 * epocas, frases_por_etapa e max_etapas (nesta ordem) e a primeira
 * palavra nao numerica vira o diretorio de treino. */
static void parsear_args_treino(char *tokens[], int ntok,
                                unsigned int *epocas,
                                unsigned int *frases_por_etapa,
                                char *dir, size_t dir_tamanho,
                                unsigned int *max_etapas)
{
    int numeros = 0;
    int i = 0;

    *epocas = 0;
    *frases_por_etapa = 0;
    *max_etapas = 0;
    if (dir != NULL && dir_tamanho > 0) {
        dir[0] = '\0';
    }
    for (i = 0; i < ntok; i++) {
        char *t = tokens[i];
        int eh_numero = t[0] != '\0';
        int j = 0;

        for (j = 0; t[j] != '\0'; j++) {
            if (t[j] < '0' || t[j] > '9') {
                eh_numero = 0;
                break;
            }
        }
        if (eh_numero) {
            numeros++;
            if (numeros == 1) {
                *epocas = (unsigned int)atoi(t);
            } else if (numeros == 2) {
                *frases_por_etapa = (unsigned int)atoi(t);
            } else if (numeros == 3) {
                *max_etapas = (unsigned int)atoi(t);
            }
        } else if (dir != NULL && dir[0] == '\0') {
            snprintf(dir, dir_tamanho, "%s", t);
        }
    }
}

/* /pensar: resolve a pergunta com raciocinio sobre os fatos conhecidos. */
static void comando_pensar(Brain *brain, const char *pergunta)
{
    char resposta[1024];

    (void)dialogue_reasoning_respond(brain, pergunta, resposta,
                                     sizeof resposta);
    output_print(resposta);
}

int main(int argc, char **argv)
{
    const char *dir_carregar = NULL;
    const char *arquivo_ler = NULL;
    const char *pasta_auto = NULL;
    const char *dir_checkpoint_auto = NULL;
    const char *arquivo_treinar = NULL;
    const char *dir_retomar = NULL;
    char dir_treino_treinar[512];
    unsigned int epocas_treinar = 0;
    unsigned int frases_por_etapa_treinar = 0;
    unsigned int max_etapas_treinar = 0;
    unsigned int max_etapas_retomar = 0;
    Brain *brain = NULL;
    char *linha = NULL;
    size_t linha_capacidade = 0;
    char resposta[1024];
    int i = 0;

    dir_treino_treinar[0] = '\0';
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--carregar") == 0 && i + 1 < argc) {
            dir_carregar = argv[++i];
        } else if (strcmp(argv[i], "--ler") == 0 && i + 1 < argc) {
            arquivo_ler = argv[++i];
        } else if (strcmp(argv[i], "--auto") == 0 && i + 1 < argc) {
            pasta_auto = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                dir_checkpoint_auto = argv[++i];
            }
        } else if (strcmp(argv[i], "--treinar") == 0 && i + 1 < argc) {
            char *tokens[4];
            int ntok = 0;

            arquivo_treinar = argv[++i];
            while (i + 1 < argc && argv[i + 1][0] != '-' && ntok < 4) {
                tokens[ntok++] = argv[++i];
            }
            parsear_args_treino(tokens, ntok, &epocas_treinar,
                                &frases_por_etapa_treinar,
                                dir_treino_treinar,
                                sizeof dir_treino_treinar,
                                &max_etapas_treinar);
        } else if (strcmp(argv[i], "--retomar") == 0 && i + 1 < argc) {
            char *tokens[1];
            int ntok = 0;

            dir_retomar = argv[++i];
            while (i + 1 < argc && argv[i + 1][0] != '-' && ntok < 1) {
                tokens[ntok++] = argv[++i];
            }
            if (ntok > 0) {
                max_etapas_retomar = (unsigned int)atoi(tokens[0]);
            }
        } else if (strcmp(argv[i], "--ajuda") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            printf("Uso: %s [--carregar <dir>] [--ler <arquivo.txt>]\n"
                   "       %s [--auto <pasta> [checkpoint]]\n"
                   "       %s [--treinar <arquivo.txt> [epocas]\n"
                   "           [frases_por_etapa] [dir] [max_etapas]]\n"
                   "       %s [--retomar <dir_treino> [max_etapas]]\n",
                   argv[0], argv[0], argv[0], argv[0]);
            printf("  --ler <arquivo.txt>   aprende do arquivo e entra no "
                   "chat\n");
            printf("  --auto <pasta> [ckpt] aprende de todos os .txt da "
                   "pasta,\n"
                   "                        salva um checkpoint e sai "
                   "(padrão: <pasta>/checkpoint)\n");
            printf("  --treinar <arq>       treina em epocas e etapas, "
                   "salva o\n"
                   "    [epocas] [fr/etapa] estado e sai (padrao: 3 epocas, "
                   "200\n"
                   "    [dir] [max_etapas]  frases por etapa)\n");
            printf("  --retomar <dir>       continua um treino pausado\n");
            return 0;
        } else {
            printf("Uso: %s [--carregar <dir>] [--ler <arquivo.txt>] "
                   "[--auto <pasta> [checkpoint]]\n"
                   "       %s [--treinar <arquivo.txt>] "
                   "[--retomar <dir_treino>]\n",
                   argv[0], argv[0]);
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

    /* Modo autonomo: aprende da pasta, salva o checkpoint e sai. */
    if (pasta_auto != NULL) {
        AutoLearnStats stats;
        int ok = 0;

        auto_stats_init(&stats);
        ok = auto_learn_folder(brain, pasta_auto, dir_checkpoint_auto,
                               &stats);
        brain_destroy(brain);
        return ok ? 0 : 1;
    }

    /* Modo treino: treina do arquivo (ou retoma) e sai. */
    if (arquivo_treinar != NULL) {
        TrainStats stats;
        int ok = 0;

        train_stats_init(&stats);
        ok = train_treinar(brain, arquivo_treinar, epocas_treinar,
                           frases_por_etapa_treinar,
                           dir_treino_treinar[0] != '\0'
                               ? dir_treino_treinar
                               : NULL,
                           max_etapas_treinar, &stats);
        train_mostrar_relatorio(&stats, arquivo_treinar);
        if (!ok) {
            printf("[treino] Falhou: %s\n", stats.motivo);
            fflush(stdout);
        }
        brain_destroy(brain);
        return ok ? 0 : 1;
    }
    if (dir_retomar != NULL) {
        TrainStats stats;
        int ok = 0;

        train_stats_init(&stats);
        ok = train_retomar(brain, dir_retomar, max_etapas_retomar,
                           &stats);
        train_mostrar_relatorio(&stats, NULL);
        if (!ok) {
            printf("[treino] Falhou: %s\n", stats.motivo);
            fflush(stdout);
        }
        brain_destroy(brain);
        return ok ? 0 : 1;
    }

    /* --ler: aprende do arquivo antes de entrar no chat. */
    if (arquivo_ler != NULL) {
        AutoLearnStats stats;

        auto_stats_init(&stats);
        if (auto_learn_file(brain, arquivo_ler, &stats)) {
            mostrar_resultado_leitura(arquivo_ler, &stats);
        } else {
            printf("[sistema] Não consegui ler o arquivo \"%s\".\n",
                   arquivo_ler);
            fflush(stdout);
        }
    }

    /* Padrões de conversa são carregados fora das rotas de fatos. */
    {
        unsigned int exemplos = 0;

        if (brain_dialogue_dataset_load_file(
                brain, "data/dataset_contexto_conversacional.tsv",
                &exemplos)) {
            printf("[diálogo] %u padrões conversacionais carregados; sem "
                   "alterar fatos.\n", exemplos);
        }
    }

    printf("Olá, Senhor. Sou o %s, pronto para conversar e aprender.\n",
           brain->name);
    printf("Comandos: /sair, /status, /memoria, /salvar <dir>,\n"
           "          /aprender <texto>, /pensar <pergunta>,\n"
           "          /ler <arquivo.txt>, /lacunas,\n"
           "          /conversas <arquivo.tsv>,\n"
           "          /auto <pasta> [checkpoint],\n"
           "          /treinar <arquivo.txt> [epocas] [frases_por_etapa]\n"
           "                   [dir] [max_etapas],\n"
           "          /retomar <dir_treino> [max_etapas]\n");
    fflush(stdout);

    while (1) {
        printf("Você: ");
        fflush(stdout);
        if (!input_read_line(&linha, &linha_capacidade)) {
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
        } else if (strcmp(linha, "/lacunas") == 0) {
            mostrar_lacunas(brain);
        } else if (strncmp(linha, "/ler ", 5) == 0) {
            const char *arquivo = linha + 5;
            AutoLearnStats stats;

            if (arquivo[0] == '\0') {
                output_print_status("Uso: /ler <arquivo.txt>");
            } else {
                auto_stats_init(&stats);
                if (auto_learn_file(brain, arquivo, &stats)) {
                    mostrar_resultado_leitura(arquivo, &stats);
                } else {
                    output_print_status("Não consegui ler esse arquivo.");
                }
            }
        } else if (strcmp(linha, "/conversas") == 0) {
            output_print_status("Uso: /conversas <arquivo.tsv>");
        } else if (strncmp(linha, "/conversas ", 11) == 0) {
            const char *arquivo = linha + 11;
            unsigned int exemplos = 0;

            if (arquivo[0] == '\0') {
                output_print_status("Uso: /conversas <arquivo.tsv>");
            } else if (brain_dialogue_dataset_load_file(
                           brain, arquivo, &exemplos)) {
                printf("[diálogo] %u padrões carregados; exemplos não são "
                       "fatos semânticos.\n", exemplos);
                fflush(stdout);
            } else {
                output_print_status("Não consegui carregar esse dataset de "
                                    "conversas; o conjunto ativo foi mantido.");
            }
        } else if (strncmp(linha, "/auto ", 6) == 0) {
            const char *resto = linha + 6;
            char pasta[512];
            char checkpoint[512];
            AutoLearnStats stats;
            int ok = 0;

            pasta[0] = '\0';
            checkpoint[0] = '\0';
            sscanf(resto, "%511s %511s", pasta, checkpoint);
            if (pasta[0] == '\0') {
                output_print_status("Uso: /auto <pasta> [checkpoint]");
            } else {
                auto_stats_init(&stats);
                ok = auto_learn_folder(
                    brain, pasta,
                    checkpoint[0] != '\0' ? checkpoint : NULL, &stats);
                if (!ok) {
                    output_print_status("O modo automático falhou.");
                }
            }
        } else if (strncmp(linha, "/treinar ", 9) == 0) {
            const char *resto = linha + 9;
            char arquivo[512];
            char tokens[4][512];
            char *ptokens[4];
            unsigned int epocas = 0;
            unsigned int frases_por_etapa = 0;
            unsigned int max_etapas = 0;
            char dir[512];
            TrainStats stats;
            int ok = 0;
            int ntok = 0;

            arquivo[0] = '\0';
            memset(tokens, 0, sizeof tokens);
            sscanf(resto, "%511s %511s %511s %511s %511s", arquivo,
                   tokens[0], tokens[1], tokens[2], tokens[3]);
            ntok = 0;
            if (tokens[0][0] != '\0') {
                ptokens[ntok++] = tokens[0];
            }
            if (tokens[1][0] != '\0') {
                ptokens[ntok++] = tokens[1];
            }
            if (tokens[2][0] != '\0') {
                ptokens[ntok++] = tokens[2];
            }
            if (tokens[3][0] != '\0') {
                ptokens[ntok++] = tokens[3];
            }
            if (arquivo[0] == '\0') {
                output_print_status("Uso: /treinar <arquivo.txt> "
                                    "[epocas] [frases_por_etapa] [dir] "
                                    "[max_etapas]");
            } else {
                parsear_args_treino(ptokens, ntok, &epocas,
                                    &frases_por_etapa, dir, sizeof dir,
                                    &max_etapas);
                train_stats_init(&stats);
                ok = train_treinar(brain, arquivo, epocas,
                                   frases_por_etapa,
                                   dir[0] != '\0' ? dir : NULL,
                                   max_etapas, &stats);
                train_mostrar_relatorio(&stats, arquivo);
                if (!ok) {
                    printf("[treino] Falhou: %s\n", stats.motivo);
                    fflush(stdout);
                }
            }
        } else if (strncmp(linha, "/retomar ", 9) == 0) {
            const char *resto = linha + 9;
            char dir[512];
            char max_tok[64];
            unsigned int max_etapas = 0;
            TrainStats stats;
            int ok = 0;

            dir[0] = '\0';
            max_tok[0] = '\0';
            sscanf(resto, "%511s %63s", dir, max_tok);
            if (dir[0] == '\0') {
                output_print_status("Uso: /retomar <dir_treino> "
                                    "[max_etapas]");
            } else {
                if (max_tok[0] != '\0') {
                    max_etapas = (unsigned int)atoi(max_tok);
                }
                train_stats_init(&stats);
                ok = train_retomar(brain, dir, max_etapas, &stats);
                train_mostrar_relatorio(&stats, NULL);
                if (!ok) {
                    printf("[treino] Falhou: %s\n", stats.motivo);
                    fflush(stdout);
                }
            }
        } else if (strncmp(linha, "/aprender ", 10) == 0) {
            const char *texto = linha + 10;

            if (texto[0] == '\0') {
                output_print_status("Uso: /aprender <texto>");
            } else {
                AutoLearnStats stats;
                int resolvidas = 0;

                auto_stats_init(&stats);
                if (!auto_learn_text(brain, texto, &stats)) {
                    output_print("Não consegui aprender esse texto, Senhor.");
                    continue;
                }
                resolvidas = (int)stats.lacunas_resolvidas;
                output_print("Aprendido, Senhor. Vou guardar isso na "
                             "memória.");
                if (stats.parou_por_limite) {
                    printf("[aprendizado] Parei por limite de segurança: %s\n",
                           stats.motivo_limite);
                    fflush(stdout);
                }
                if (resolvidas > 0) {
                    printf("[curiosidade] Isso respondeu %d lacuna%s "
                           "aberta%s. Agora sei responder!\n",
                           resolvidas, resolvidas == 1 ? "" : "s",
                           resolvidas == 1 ? "" : "s");
                    fflush(stdout);
                }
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
                if (auto_eh_pergunta(linha)) {
                    printf("[curiosidade] Anotei essa dúvida como lacuna "
                           "de conhecimento. Se eu ler um texto com a "
                           "resposta, vou aprender.\n");
                    fflush(stdout);
                }
            }
            brain_tick(brain);
        }
    }

    output_print_status("Até logo, Senhor.");
    free(linha);
    brain_destroy(brain);
    return 0;
}
