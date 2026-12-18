#define _POSIX_C_SOURCE 200809L
/* checkpoint.c - Checkpoints do cerebro inteiro (Etapa 10).
 * Salva no diretorio:
 *   networks.bin   - rede linguistica principal (binario versionado)
 *   vocabulary.txt - lexico (texto, uma palavra por linha)
 *   facts.txt      - fatos semânticos: quatro campos legados ou quinto campo
 *                    com tipo explícito da entidade
 *   episodes.txt   - episodios da memoria episodica (um por linha)
 *   concepts.txt   - conceitos da rede semantica (um por linha)
 *   relations.txt  - relacoes entre conceitos (uma por linha)
 *   brain.json     - nome, tick e contagens
 * O diretorio e criado se nao existir. O load le os mesmos arquivos
 * e substitui lexico, rede linguistica, fatos, episodios, conceitos,
 * relacoes, nome e tick. Arquivos de conhecimento ausentes (checkpoints
 * antigos) deixam a respectiva estrutura vazia, sem erro.
 * Em pt-BR. */
#include "storage/checkpoint_internal.h"

#include "core/brain.h"
#include "language/autoregressive.h"
#include "language/lexical_network.h"
#include "language/semantic_network.h"
#include "learning/autonomous_learning.h"
#include "memory/distributed_memory.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "storage/neural_storage.h"
#include "storage/vocabulary_storage.h"

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define CHECKPOINT_PATH_SIZE 2048

/* Garante que o diretorio existe (cria se preciso). Devolve 1 se ok.
 * Estilo mkdir -p: cria cada componente pai que faltar. Sem isso,
 * salvar num caminho cujo pai nao existe (ex.: /tmp inexistente ou
 * sem gravacao no Termux) falhava com ENOENT e derrubava o save
 * inteiro. EEXIST em um componente e tolerado; se no fim o caminho
 * nao for um diretorio, devolve 0. */
static int garantir_diretorio(const char *dir)
{
    struct stat st;
    char copia[CHECKPOINT_PATH_SIZE];
    size_t i = 0;

    if (dir == NULL || dir[0] == '\0' || strlen(dir) >= sizeof copia) {
        return 0;
    }
    if (stat(dir, &st) == 0) {
        return S_ISDIR(st.st_mode) ? 1 : 0;
    }
    snprintf(copia, sizeof copia, "%s", dir);
    for (i = 1; copia[i] != '\0'; i++) {
        if (copia[i] == '/') {
            copia[i] = '\0';
            if (mkdir(copia, 0755) != 0 && errno != EEXIST) {
                return 0;
            }
            copia[i] = '/';
        }
    }
    if (mkdir(copia, 0755) == 0) {
        return 1;
    }
    if (errno == EEXIST) {
        return stat(dir, &st) == 0 && S_ISDIR(st.st_mode) ? 1 : 0;
    }
    return 0;
}

/* Monta "dir/arquivo" em destino. Devolve 0 se o caminho nao couber. */
static int juntar_caminho(char *destino, size_t destino_tamanho,
                          const char *dir, const char *arquivo)
{
    int tamanho = 0;

    if (destino == NULL || destino_tamanho == 0 || dir == NULL ||
        arquivo == NULL) {
        return 0;
    }
    tamanho = snprintf(destino, destino_tamanho, "%s/%s", dir, arquivo);
    return tamanho >= 0 && (size_t)tamanho < destino_tamanho;
}

/* Salva os fatos semanticos em facts.txt (um por linha). */
static int salvar_fatos(Brain *brain, const char *dir)
{
    char caminho[CHECKPOINT_PATH_SIZE];
    FILE *f = NULL;
    unsigned int i = 0;

    if (brain == NULL || brain->semmem == NULL ||
        !juntar_caminho(caminho, sizeof caminho, dir, "facts.txt")) {
        return 0;
    }
    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < brain->semmem->count; i++) {
        Fact *fato = &brain->semmem->facts[i];
        if (fprintf(f, "%s|%s|%s|%.*g|%d\n", fato->subject,
                    fato->relation, fato->object, FLT_DECIMAL_DIG,
                    (double)fato->confidence, (int)fato->subject_type) < 0) {
            fclose(f);
            return 0;
        }
    }
    return fclose(f) == 0;
}

/* Salva os episodios em episodes.txt (um por linha). */
static int salvar_episodios(Brain *brain, const char *dir)
{
    char caminho[CHECKPOINT_PATH_SIZE];
    FILE *f = NULL;
    unsigned int i = 0;

    if (brain == NULL || brain->episodic == NULL ||
        !juntar_caminho(caminho, sizeof caminho, dir, "episodes.txt")) {
        return 0;
    }
    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < brain->episodic->count; i++) {
        Episode *ep = &brain->episodic->episodes[i];
        if (fprintf(f, "%lu|%.3f|%s\n", ep->tick,
                    (double)ep->importance, ep->text) < 0) {
            fclose(f);
            return 0;
        }
    }
    return fclose(f) == 0;
}

/* Salva conceitos e relacoes da rede semantica. */
static int salvar_conceitos(Brain *brain, const char *dir)
{
    char caminho[CHECKPOINT_PATH_SIZE];
    FILE *f = NULL;
    unsigned int i = 0;

    if (brain == NULL || brain->semnet == NULL ||
        !juntar_caminho(caminho, sizeof caminho, dir, "concepts.txt")) {
        return 0;
    }
    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < brain->semnet->concept_count; i++) {
        if (fprintf(f, "%s\n", brain->semnet->concepts[i].name) < 0) {
            fclose(f);
            return 0;
        }
    }
    if (fclose(f) != 0) {
        return 0;
    }

    if (!juntar_caminho(caminho, sizeof caminho, dir, "relations.txt")) {
        return 0;
    }
    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < brain->semnet->relation_count; i++) {
        Relation *rel = &brain->semnet->relations[i];
        const char *de = "?";
        const char *para = "?";
        unsigned int j = 0;
        for (j = 0; j < brain->semnet->concept_count; j++) {
            if (brain->semnet->concepts[j].id == rel->from_id) {
                de = brain->semnet->concepts[j].name;
            }
            if (brain->semnet->concepts[j].id == rel->to_id) {
                para = brain->semnet->concepts[j].name;
            }
        }
        if (fprintf(f, "%s|%s|%d|%.3f\n", de, para, rel->type,
                    (double)rel->strength) < 0) {
            fclose(f);
            return 0;
        }
    }
    return fclose(f) == 0;
}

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

/* Lê confiança/importância persistida, sempre limitada ao intervalo 0–1. */
static int ler_valor_0_1(const char *texto, float *valor)
{
    char *fim = NULL;
    float lido = 0.0f;

    if (texto == NULL || valor == NULL) {
        return 0;
    }
    errno = 0;
    lido = strtof(texto, &fim);
    if (fim == texto || errno == ERANGE || !isfinite(lido)) {
        return 0;
    }
    while (*fim != '\0' && isspace((unsigned char)*fim)) {
        fim++;
    }
    if (*fim != '\0' || lido < 0.0f || lido > 1.0f) {
        return 0;
    }
    *valor = lido;
    return 1;
}

/* Tipo persistido é estrito: somente códigos definidos são aceitos. */
static int ler_tipo_entidade(const char *texto, SemanticEntityType *tipo)
{
    char *fim = NULL;
    long valor;

    if (texto == NULL || tipo == NULL) {
        return 0;
    }
    errno = 0;
    valor = strtol(texto, &fim, 10);
    if (fim == texto || errno == ERANGE) {
        return 0;
    }
    while (*fim != '\0' && isspace((unsigned char)*fim)) {
        fim++;
    }
    if (*fim != '\0' ||
        (valor != SEMANTIC_ENTITY_UNKNOWN &&
         valor != SEMANTIC_ENTITY_CITY &&
         valor != SEMANTIC_ENTITY_COUNTRY)) {
        return 0;
    }
    *tipo = (SemanticEntityType)valor;
    return 1;
}

/* Repara fatos com o objeto truncado (definida abaixo, depois de
 * carregar_conhecimento, que a chama). */
static void reparar_fatos_malformados(Brain *brain);

/* Arquivos opcionais ausentes mantêm compatibilidade com checkpoints antigos;
 * outros erros de abertura precisam abortar a carga. */
static int abrir_arquivo_conhecimento(const char *caminho, FILE **arquivo)
{
    if (caminho == NULL || arquivo == NULL) {
        return 0;
    }
    errno = 0;
    *arquivo = fopen(caminho, "r");
    return *arquivo != NULL || errno == ENOENT;
}

static int fechar_arquivo_conhecimento(FILE *arquivo)
{
    int ok = 0;

    if (arquivo == NULL) {
        return 0;
    }
    ok = ferror(arquivo) == 0;
    if (fclose(arquivo) != 0) {
        ok = 0;
    }
    return ok;
}

/* Carrega fatos, episodios, conceitos e relacoes (arquivos opcionais). */
static int carregar_conhecimento(Brain *brain, const char *dir)
{
    char caminho[512];
    char linha[512];
    FILE *f = NULL;
    char *campos[5];

    /* Conceitos primeiro, para as relacoes acharem os ids. */
    if (!juntar_caminho(caminho, sizeof caminho, dir, "concepts.txt")) {
        return 0;
    }
    if (!abrir_arquivo_conhecimento(caminho, &f)) {
        return 0;
    }
    if (f != NULL) {
        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (linha[0] != '\0') {
                semnet_add_concept(brain->semnet, linha);
            }
        }
        if (!fechar_arquivo_conhecimento(f)) {
            return 0;
        }
    }
    if (!juntar_caminho(caminho, sizeof caminho, dir, "relations.txt")) {
        return 0;
    }
    if (!abrir_arquivo_conhecimento(caminho, &f)) {
        return 0;
    }
    if (f != NULL) {
        int valido = 1;

        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (dividir_campos(linha, campos, 4) == 4) {
                float confianca = 0.0f;

                if (!ler_valor_0_1(campos[3], &confianca)) {
                    valido = 0;
                    break;
                }
                semnet_add_relation(brain->semnet, campos[0], campos[1],
                                    atoi(campos[2]), confianca);
            }
        }
        if (!fechar_arquivo_conhecimento(f) || !valido) {
            return 0;
        }
    }
    if (!juntar_caminho(caminho, sizeof caminho, dir, "facts.txt")) {
        return 0;
    }
    if (!abrir_arquivo_conhecimento(caminho, &f)) {
        return 0;
    }
    if (f != NULL) {
        int valido = 1;

        while (fgets(linha, sizeof linha, f) != NULL) {
            int n_campos;
            float confianca = 0.0f;
            SemanticEntityType tipo = SEMANTIC_ENTITY_UNKNOWN;

            linha[strcspn(linha, "\r\n")] = '\0';
            n_campos = dividir_campos(linha, campos, 5);
            if (n_campos != 4 && n_campos != 5) {
                continue;
            }
            if (!ler_valor_0_1(campos[3], &confianca) ||
                (n_campos == 5 &&
                 !ler_tipo_entidade(campos[4], &tipo)) ||
                !semmem_add_fact_typed(brain->semmem, campos[0], campos[1],
                                       campos[2], confianca, tipo)) {
                valido = 0;
                break;
            }
        }
        if (!fechar_arquivo_conhecimento(f) || !valido) {
            return 0;
        }
    }
    if (!juntar_caminho(caminho, sizeof caminho, dir, "episodes.txt")) {
        return 0;
    }
    if (!abrir_arquivo_conhecimento(caminho, &f)) {
        return 0;
    }
    if (f != NULL) {
        int valido = 1;

        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (dividir_campos(linha, campos, 3) == 3) {
                float importancia = 0.0f;

                if (!ler_valor_0_1(campos[1], &importancia)) {
                    valido = 0;
                    break;
                }
                episodic_add(brain->episodic, campos[2],
                             (unsigned long)atol(campos[0]),
                             importancia);
            }
        }
        if (!fechar_arquivo_conhecimento(f) || !valido) {
            return 0;
        }
    }
    /* Fatos malformados de versoes antigas: o extrair_fato antigo
     * guardava so a ULTIMA palavra como objeto ("Funcionar é
     * processar palavras para gerar respostas." virava
     * (funcionar, é, respostas)). O objeto certo e reconstruido do
     * episodio "Aprendeu: ..." correspondente. So corrige em
     * memoria o que foi carregado — nao muda o formato: o proximo
     * /salvar grava o fato reparado. Fatos legitimos de uma palavra
     * ("capital é paris") nao mudam: o objeto re-extraido e igual. */
    reparar_fatos_malformados(brain);
    return 1;
}

/* Repara fatos com o objeto truncado na ultima palavra, usando o
 * episodio "Aprendeu: ..." que deu origem ao fato. */
static void reparar_fatos_malformados(Brain *brain)
{
    unsigned int i = 0;
    unsigned int j = 0;

    if (brain == NULL || brain->semmem == NULL ||
        brain->episodic == NULL) {
        return;
    }
    for (i = 0; i < brain->semmem->count; i++) {
        Fact *fato = &brain->semmem->facts[i];
        char sujeito[64];
        char objeto[64];

        if (strcmp(fato->relation, "é") != 0) {
            continue;
        }
        if (strchr(fato->object, ' ') != NULL) {
            continue; /* objeto ja e uma frase */
        }
        for (j = 0; j < brain->episodic->count; j++) {
            const char *texto = brain->episodic->episodes[j].text;
            size_t no = 0;
            size_t fo = 0;

            if (strncmp(texto, "Aprendeu: ", 10) != 0) {
                continue;
            }
            if (!brain_extrair_fato(texto + 10, sujeito,
                                    sizeof sujeito, objeto,
                                    sizeof objeto)) {
                continue;
            }
            if (strcmp(sujeito, fato->subject) != 0) {
                continue;
            }
            if (strchr(objeto, ' ') == NULL) {
                continue; /* objeto de uma palavra: nada a reparar */
            }
            /* O objeto malformado e a ultima palavra do objeto
             * certo ("respostas" no fim de "processar palavras
             * para gerar respostas"). */
            no = strlen(objeto);
            fo = strlen(fato->object);
            if (no > fo && strcmp(objeto + no - fo, fato->object) == 0 &&
                objeto[no - fo - 1] == ' ') {
                snprintf(fato->object, sizeof fato->object, "%s",
                         objeto);
                break;
            }
        }
    }
}

/* Treina os bigramas de um episodio salvo: tira o prefixo
 * ("Aprendeu: ") e treina o texto. Logs de conversa ("Usuário: ...
 * | Resposta: ...") NAO alimentam o preditor: eles sao o registro
 * do que foi perguntado e respondido, nao conteudo aprendido. Se
 * entrassem, a propria pergunta viraria vocabulario conhecido (e a
 * trava de assunto desconhecido deixaria de funcionar) e o cerebro
 * passaria a ecoar perguntas como resposta. */
static void treinar_episodio(Brain *brain, const char *texto)
{
    const char *p = texto;

    if (strncmp(p, "Usuário: ", 10) == 0) {
        return;
    }
    if (strncmp(p, "Aprendeu: ", 10) == 0) {
        autoreg_train_text(brain->autoreg, p + 10);
        return;
    }
    autoreg_train_text(brain->autoreg, p);
}

/* Reconstrói os bigramas autorregressivos a partir dos episodios
 * salvos. O checkpoint nao serializa os bigramas: sem isso, um
 * cerebro carregado teria o preditor
 * vazio e a geracao de respostas nunca funcionaria com um
 * checkpoint antigo. Nao muda o formato do checkpoint — so
 * re-treina em memoria com o que ja estava salvo.
 *
 * So episodios, nao fatos: os fatos ("capital de frança") gerariam
 * bigramas que nunca ocorreram nas frases aprendidas ("capital ->
 * de", "capital -> é") e inflariam as contagens a cada carga,
 * quebrando a igualdade entre treino direto e treino em etapas.
 * Todo fato tem o seu episodio ("Aprendeu: ..."), entao nada se
 * perde: os bigramas sao os das frases que o cerebro realmente
 * leu. A carga substitui o conhecimento (como o lexico), por isso
 * os pares comecam do zero. */
void checkpoint_reconstruir_bigramas(Brain *brain)
{
    unsigned int i = 0;

    if (brain == NULL || brain->autoreg == NULL) {
        return;
    }
    autoreg_limpar(brain->autoreg);
    if (brain->episodic != NULL) {
        for (i = 0; i < brain->episodic->count; i++) {
            treinar_episodio(brain, brain->episodic->episodes[i].text);
        }
    }
}

static int escrever_string_json(FILE *f, const char *texto)
{
    const unsigned char *p = (const unsigned char *)texto;

    if (f == NULL || texto == NULL || fputc('"', f) == EOF) {
        return 0;
    }
    for (; *p != '\0'; p++) {
        switch (*p) {
        case '"':
            if (fputs("\\\"", f) == EOF) return 0;
            break;
        case '\\':
            if (fputs("\\\\", f) == EOF) return 0;
            break;
        case '\b':
            if (fputs("\\b", f) == EOF) return 0;
            break;
        case '\f':
            if (fputs("\\f", f) == EOF) return 0;
            break;
        case '\n':
            if (fputs("\\n", f) == EOF) return 0;
            break;
        case '\r':
            if (fputs("\\r", f) == EOF) return 0;
            break;
        case '\t':
            if (fputs("\\t", f) == EOF) return 0;
            break;
        default:
            if (*p < 0x20) {
                if (fprintf(f, "\\u%04x", (unsigned int)*p) < 0) {
                    return 0;
                }
            } else if (fputc(*p, f) == EOF) {
                return 0;
            }
            break;
        }
    }
    return fputc('"', f) != EOF;
}

#define CHECKPOINT_ADAPTIVE_MAX_NEURONS 10000u
#define CHECKPOINT_ADAPTIVE_MAX_SYNAPSES 100000u

static int salvar_token_bindings(const LearningEngine *learning,
                                 const char *dir)
{
    char caminho[CHECKPOINT_PATH_SIZE];
    FILE *f;
    unsigned int i;

    if (learning == NULL ||
        !juntar_caminho(caminho, sizeof caminho, dir, "token_bindings.txt")) {
        return 0;
    }
    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < learning->binding_count; i++) {
        if (fprintf(f, "%s|%lu\n", learning->bindings[i].token,
                    learning->bindings[i].neuron_id) < 0) {
            fclose(f);
            return 0;
        }
    }
    return fclose(f) == 0;
}

static int carregar_token_bindings(const char *caminho,
                                   TokenBinding **out_bindings,
                                   unsigned int *out_count)
{
    FILE *f;
    char linha[LEARNING_TOKEN_MAX_BYTES + 32u];
    TokenBinding *bindings = NULL;
    unsigned int count = 0;
    unsigned int capacity = 0;
    int ok = 1;

    if (caminho == NULL || out_bindings == NULL || out_count == NULL) {
        return 0;
    }
    *out_bindings = NULL;
    *out_count = 0;
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0;
    }
    while (fgets(linha, sizeof linha, f) != NULL) {
        size_t length = strlen(linha);
        char *separator;
        char *id_text;
        char *end = NULL;
        unsigned long id;
        size_t token_length;

        if (length > 0 && linha[length - 1] == '\n') {
            linha[--length] = '\0';
        } else if (!feof(f) || fgetc(f) != EOF) {
            ok = 0;
            break;
        }
        if (length > 0 && linha[length - 1] == '\r') {
            linha[--length] = '\0';
        }
        separator = strchr(linha, '|');
        if (separator == NULL || strchr(separator + 1, '|') != NULL) {
            ok = 0;
            break;
        }
        token_length = (size_t)(separator - linha);
        *separator = '\0';
        id_text = separator + 1;
        if (token_length == 0 || token_length > LEARNING_TOKEN_MAX_BYTES ||
            id_text[0] == '\0') {
            ok = 0;
            break;
        }
        {
            const char *digit;
            for (digit = id_text; *digit != '\0'; digit++) {
                if (*digit < '0' || *digit > '9') {
                    ok = 0;
                    break;
                }
            }
            if (!ok) {
                break;
            }
        }
        errno = 0;
        id = strtoul(id_text, &end, 10);
        if (errno == ERANGE || end == id_text || *end != '\0' || id == 0 ||
            count >= CHECKPOINT_ADAPTIVE_MAX_NEURONS) {
            ok = 0;
            break;
        }
        if (count == capacity) {
            unsigned int next = capacity == 0 ? 16u : capacity * 2u;
            TokenBinding *grown;

            if (next > CHECKPOINT_ADAPTIVE_MAX_NEURONS) {
                next = CHECKPOINT_ADAPTIVE_MAX_NEURONS;
            }
            grown = realloc(bindings, (size_t)next * sizeof *grown);
            if (grown == NULL) {
                ok = 0;
                break;
            }
            bindings = grown;
            capacity = next;
        }
        memcpy(bindings[count].token, linha, token_length + 1u);
        bindings[count].neuron_id = id;
        count++;
    }
    if (ferror(f)) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        free(bindings);
        return 0;
    }
    *out_bindings = bindings;
    *out_count = count;
    return 1;
}

static int checkpoint_regular_file(const char *path, int *exists)
{
    struct stat st;

    if (path == NULL || exists == NULL) {
        return 0;
    }
    if (lstat(path, &st) == 0) {
        if (!S_ISREG(st.st_mode)) {
            return 0;
        }
        *exists = 1;
        return 1;
    }
    if (errno == ENOENT) {
        *exists = 0;
        return 1;
    }
    return 0;
}

static NeuralNetwork *criar_rede_adaptativa_legada(void)
{
    NeuralNetwork *net = network_create(9, "aprendizado", 32);
    unsigned long ids[32];
    unsigned int i;

    if (net == NULL) {
        return NULL;
    }
    for (i = 0; i < 32; i++) {
        ids[i] = network_add_neuron(net, SPEC_GERAL);
        if (ids[i] == 0) {
            network_destroy(net);
            return NULL;
        }
    }
    for (i = 0; i + 1 < 32; i++) {
        if (!network_add_synapse(net, ids[i], ids[i + 1], 0.5f)) {
            network_destroy(net);
            return NULL;
        }
    }
    return net;
}

static int checkpoint_network_budget(const Brain *brain,
                                     const NeuralNetwork *old_language,
                                     const NeuralNetwork *old_adaptive,
                                     const NeuralNetwork *new_language,
                                     unsigned int *available_neurons,
                                     unsigned int *available_synapses)
{
    const NeuralRegion *regions[4];
    size_t neurons = 0;
    size_t synapses = 0;
    int r;

    if (brain == NULL || available_neurons == NULL ||
        available_synapses == NULL) {
        return 0;
    }
    regions[0] = brain->cognitive;
    regions[1] = brain->linguistic;
    regions[2] = brain->memory_region;
    regions[3] = brain->adaptive;
    for (r = 0; r < 4; r++) {
        const NeuralRegion *region = regions[r];
        unsigned int i;

        if (region == NULL) {
            return 0;
        }
        for (i = 0; i < region->network_count; i++) {
            const NeuralNetwork *net = region->networks[i];

            if (net == NULL) {
                return 0;
            }
            if (net == old_language || net == old_adaptive) {
                continue;
            }
            if ((size_t)net->neuron_count > SIZE_MAX - neurons ||
                (size_t)net->synapse_count > SIZE_MAX - synapses) {
                return 0;
            }
            neurons += (size_t)net->neuron_count;
            synapses += (size_t)net->synapse_count;
        }
    }
    if (new_language != NULL) {
        if ((size_t)new_language->neuron_count > SIZE_MAX - neurons ||
            (size_t)new_language->synapse_count > SIZE_MAX - synapses) {
            return 0;
        }
        neurons += (size_t)new_language->neuron_count;
        synapses += (size_t)new_language->synapse_count;
    }
    if (neurons > brain->limits.max_neurons ||
        synapses > brain->limits.max_synapses) {
        return 0;
    }
    *available_neurons = brain->limits.max_neurons - (unsigned int)neurons;
    *available_synapses = brain->limits.max_synapses - (unsigned int)synapses;
    return 1;
}

static int carregar_estado_adaptativo(const char *dir,
                                      NeuralNetwork **out_net,
                                      TokenBinding **out_bindings,
                                      unsigned int *out_count,
                                      unsigned int max_neurons,
                                      unsigned int max_synapses)
{
    char caminho_net[CHECKPOINT_PATH_SIZE];
    char caminho_bindings[CHECKPOINT_PATH_SIZE];
    int has_net = 0;
    int has_bindings = 0;
    NeuralNetwork *net = NULL;
    TokenBinding *bindings = NULL;
    unsigned int count = 0;

    if (out_net == NULL || out_bindings == NULL || out_count == NULL ||
        !juntar_caminho(caminho_net, sizeof caminho_net, dir,
                        "adaptive_network.bin") ||
        !juntar_caminho(caminho_bindings, sizeof caminho_bindings, dir,
                        "token_bindings.txt") ||
        !checkpoint_regular_file(caminho_net, &has_net) ||
        !checkpoint_regular_file(caminho_bindings, &has_bindings) ||
        has_net != has_bindings) {
        return 0;
    }
    if (max_neurons > CHECKPOINT_ADAPTIVE_MAX_NEURONS) {
        max_neurons = CHECKPOINT_ADAPTIVE_MAX_NEURONS;
    }
    if (max_synapses > CHECKPOINT_ADAPTIVE_MAX_SYNAPSES) {
        max_synapses = CHECKPOINT_ADAPTIVE_MAX_SYNAPSES;
    }
    if (!has_net) {
        if (max_neurons < 32u || max_synapses < 31u) {
            return 0;
        }
        net = criar_rede_adaptativa_legada();
        if (net == NULL) {
            return 0;
        }
    } else {
        net = neural_storage_load_limited(caminho_net, max_neurons,
                                          max_synapses);
        if (net == NULL ||
            !carregar_token_bindings(caminho_bindings, &bindings, &count) ||
            !learning_bindings_validate(net, bindings, count)) {
            network_destroy(net);
            free(bindings);
            return 0;
        }
    }
    *out_net = net;
    *out_bindings = bindings;
    *out_count = count;
    return 1;
}

/* Salva um checkpoint completo do cerebro no diretorio dir.
 * Devolve 1 se ok. */
static int checkpoint_write_files(Brain *brain, const char *dir)
{
    char caminho_rede[CHECKPOINT_PATH_SIZE];
    char caminho_vocab[CHECKPOINT_PATH_SIZE];
    char caminho_json[CHECKPOINT_PATH_SIZE];
    char caminho_adaptativa[CHECKPOINT_PATH_SIZE];
    FILE *f = NULL;
    NeuralNetwork *rede = NULL;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    if (!garantir_diretorio(dir)) {
        return 0;
    }
    if (!juntar_caminho(caminho_rede, sizeof caminho_rede, dir,
                        "networks.bin") ||
        !juntar_caminho(caminho_vocab, sizeof caminho_vocab, dir,
                        "vocabulary.txt") ||
        !juntar_caminho(caminho_json, sizeof caminho_json, dir,
                        "brain.json") ||
        !juntar_caminho(caminho_adaptativa, sizeof caminho_adaptativa, dir,
                        "adaptive_network.bin")) {
        return 0;
    }

    /* Rede linguistica principal: a primeira rede da regiao linguistica. */
    rede = NULL;
    if (brain->linguistic != NULL && brain->linguistic->network_count > 0) {
        rede = brain->linguistic->networks[0];
    }
    if (rede == NULL) {
        return 0;
    }
    if (!neural_storage_save(rede, caminho_rede)) {
        return 0;
    }
    if (brain->learning == NULL || brain->learning->net == NULL ||
        !learning_bindings_validate(brain->learning->net,
                                    brain->learning->bindings,
                                    brain->learning->binding_count) ||
        !neural_storage_save(brain->learning->net, caminho_adaptativa) ||
        !salvar_token_bindings(brain->learning, dir)) {
        return 0;
    }
    if (!vocabulary_storage_save(brain->lexicon, caminho_vocab)) {
        return 0;
    }
    if (!salvar_fatos(brain, dir) || !salvar_episodios(brain, dir) ||
        !salvar_conceitos(brain, dir)) {
        return 0;
    }
    f = fopen(caminho_json, "w");
    if (f == NULL) {
        return 0;
    }
    if (fprintf(f, "{\n  \"nome\": ") < 0 ||
        !escrever_string_json(f, brain->name) ||
        fprintf(f, ",\n  \"tick\": %lu,\n", brain->tick) < 0 ||
        fprintf(f, "  \"palavras\": %u,\n",
                lexicon_count(brain->lexicon)) < 0 ||
        fprintf(f, "  \"conceitos\": %u,\n",
                semnet_concept_count(brain->semnet)) < 0 ||
        fprintf(f, "  \"relacoes\": %u,\n",
                semnet_relation_count(brain->semnet)) < 0 ||
        fprintf(f, "  \"episodios\": %u,\n",
                episodic_count(brain->episodic)) < 0 ||
        fprintf(f, "  \"fatos\": %u,\n",
                semmem_count(brain->semmem)) < 0 ||
        fprintf(f, "  \"padroes\": %u\n",
                distmem_count(brain->distmem)) < 0 ||
        fprintf(f, "}\n") < 0) {
        fclose(f);
        return 0;
    }
    if (fclose(f) != 0) {
        return 0;
    }
    return 1;
}

/* Nomes de todos os arquivos que compõem um checkpoint. */
static const char *const checkpoint_arquivos[] = {
    "networks.bin", "adaptive_network.bin", "token_bindings.txt",
    "vocabulary.txt", "facts.txt", "episodes.txt", "concepts.txt",
    "relations.txt", "brain.json"
};

#define CHECKPOINT_ARQUIVOS_COUNT \
    (sizeof checkpoint_arquivos / sizeof checkpoint_arquivos[0])

/* Remove apenas os arquivos criados dentro do diretório temporário privado. */
static void checkpoint_remover_estagio(const char *estagio)
{
    char caminho[CHECKPOINT_PATH_SIZE];
    char backup[CHECKPOINT_PATH_SIZE];
    size_t i;

    if (estagio == NULL || estagio[0] == '\0') {
        return;
    }
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        if (juntar_caminho(caminho, sizeof caminho, estagio,
                           checkpoint_arquivos[i])) {
            (void)unlink(caminho);
        }
    }
    if (juntar_caminho(backup, sizeof backup, estagio, ".backup")) {
        for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
            if (juntar_caminho(caminho, sizeof caminho, backup,
                               checkpoint_arquivos[i])) {
                (void)unlink(caminho);
            }
        }
        (void)rmdir(backup);
    }
    (void)rmdir(estagio);
}

/* Corpo interno de save; o chamador mantém brain->lock. A escrita ocorre em
 * diretório temporário e preserva rollback durante a publicação. */
static int checkpoint_save_locked(Brain *brain, const char *dir)
{
    char estagio[CHECKPOINT_PATH_SIZE];
    char backup[CHECKPOINT_PATH_SIZE];
    char caminho_novo[CHECKPOINT_PATH_SIZE];
    char caminho_final[CHECKPOINT_PATH_SIZE];
    char caminho_backup[CHECKPOINT_PATH_SIZE];
    struct stat st;
    int existia[CHECKPOINT_ARQUIVOS_COUNT] = {0};
    int movido_backup[CHECKPOINT_ARQUIVOS_COUNT] = {0};
    int publicado[CHECKPOINT_ARQUIVOS_COUNT] = {0};
    int rollback_ok = 1;
    size_t i;
    int tamanho;

    if (brain == NULL || dir == NULL || !garantir_diretorio(dir)) {
        return 0;
    }
    tamanho = snprintf(estagio, sizeof estagio,
                       "%s/.checkpoint-stage-XXXXXX", dir);
    if (tamanho < 0 || (size_t)tamanho >= sizeof estagio ||
        mkdtemp(estagio) == NULL) {
        return 0;
    }
    if (!juntar_caminho(backup, sizeof backup, estagio, ".backup") ||
        mkdir(backup, 0700) != 0 || !checkpoint_write_files(brain, estagio)) {
        checkpoint_remover_estagio(estagio);
        return 0;
    }

    /* Pré-valida os destinos antes de mover qualquer arquivo existente. */
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        if (!juntar_caminho(caminho_final, sizeof caminho_final, dir,
                            checkpoint_arquivos[i]) ||
            !juntar_caminho(caminho_novo, sizeof caminho_novo, estagio,
                            checkpoint_arquivos[i]) ||
            !juntar_caminho(caminho_backup, sizeof caminho_backup, backup,
                            checkpoint_arquivos[i])) {
            checkpoint_remover_estagio(estagio);
            return 0;
        }
        if (lstat(caminho_final, &st) == 0) {
            if (!S_ISREG(st.st_mode)) {
                checkpoint_remover_estagio(estagio);
                return 0;
            }
            existia[i] = 1;
        } else if (errno != ENOENT) {
            checkpoint_remover_estagio(estagio);
            return 0;
        }
        if (lstat(caminho_novo, &st) != 0 || !S_ISREG(st.st_mode)) {
            checkpoint_remover_estagio(estagio);
            return 0;
        }
    }

    /* Guarda primeiro os antigos; se qualquer rename falhar, restaura-os. */
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        if (!existia[i]) {
            continue;
        }
        (void)juntar_caminho(caminho_final, sizeof caminho_final, dir,
                             checkpoint_arquivos[i]);
        (void)juntar_caminho(caminho_backup, sizeof caminho_backup, backup,
                             checkpoint_arquivos[i]);
        if (rename(caminho_final, caminho_backup) != 0) {
            goto rollback;
        }
        movido_backup[i] = 1;
    }

    /* Só torna visível um arquivo depois que a geração inteira foi escrita. */
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        (void)juntar_caminho(caminho_novo, sizeof caminho_novo, estagio,
                             checkpoint_arquivos[i]);
        (void)juntar_caminho(caminho_final, sizeof caminho_final, dir,
                             checkpoint_arquivos[i]);
        if (rename(caminho_novo, caminho_final) != 0) {
            goto rollback;
        }
        publicado[i] = 1;
    }

    checkpoint_remover_estagio(estagio);
    return 1;

rollback:
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        if (publicado[i]) {
            (void)juntar_caminho(caminho_final, sizeof caminho_final, dir,
                                 checkpoint_arquivos[i]);
            if (unlink(caminho_final) != 0 && errno != ENOENT) {
                rollback_ok = 0;
            }
        }
    }
    for (i = 0; i < CHECKPOINT_ARQUIVOS_COUNT; i++) {
        if (movido_backup[i]) {
            (void)juntar_caminho(caminho_backup, sizeof caminho_backup,
                                 backup, checkpoint_arquivos[i]);
            (void)juntar_caminho(caminho_final, sizeof caminho_final, dir,
                                 checkpoint_arquivos[i]);
            if (rename(caminho_backup, caminho_final) != 0) {
                rollback_ok = 0;
            }
        }
    }
    /* Se a restauração falhar, preserva o diretório oculto com os backups. */
    if (rollback_ok) {
        checkpoint_remover_estagio(estagio);
    }
    return 0;
}

int checkpoint_save(Brain *brain, const char *dir)
{
    int ok = 0;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    pthread_mutex_lock(&brain->lock);
    ok = checkpoint_save_locked(brain, dir);
    pthread_mutex_unlock(&brain->lock);
    return ok;
}

static int json_ler_hex4(const char **cursor, unsigned int *codigo)
{
    const char *p = NULL;
    unsigned int valor = 0;
    unsigned int i = 0;

    if (cursor == NULL || *cursor == NULL || codigo == NULL) {
        return 0;
    }
    p = *cursor;
    for (i = 0; i < 4; i++) {
        unsigned int digito = 0;

        if (p[i] >= '0' && p[i] <= '9') {
            digito = (unsigned int)(p[i] - '0');
        } else if (p[i] >= 'a' && p[i] <= 'f') {
            digito = (unsigned int)(p[i] - 'a' + 10);
        } else if (p[i] >= 'A' && p[i] <= 'F') {
            digito = (unsigned int)(p[i] - 'A' + 10);
        } else {
            return 0;
        }
        valor = (valor << 4) | digito;
    }
    *cursor = p + 4;
    *codigo = valor;
    return 1;
}

static int json_anexar_utf8(char *destino, size_t capacidade, size_t *usados,
                            unsigned int codigo)
{
    unsigned char bytes[4];
    size_t tamanho = 0;

    if (destino == NULL || usados == NULL || codigo == 0 ||
        codigo > 0x10ffff || (codigo >= 0xd800 && codigo <= 0xdfff)) {
        return 0;
    }
    if (codigo <= 0x7f) {
        bytes[0] = (unsigned char)codigo;
        tamanho = 1;
    } else if (codigo <= 0x7ff) {
        bytes[0] = (unsigned char)(0xc0 | (codigo >> 6));
        bytes[1] = (unsigned char)(0x80 | (codigo & 0x3f));
        tamanho = 2;
    } else if (codigo <= 0xffff) {
        bytes[0] = (unsigned char)(0xe0 | (codigo >> 12));
        bytes[1] = (unsigned char)(0x80 | ((codigo >> 6) & 0x3f));
        bytes[2] = (unsigned char)(0x80 | (codigo & 0x3f));
        tamanho = 3;
    } else {
        bytes[0] = (unsigned char)(0xf0 | (codigo >> 18));
        bytes[1] = (unsigned char)(0x80 | ((codigo >> 12) & 0x3f));
        bytes[2] = (unsigned char)(0x80 | ((codigo >> 6) & 0x3f));
        bytes[3] = (unsigned char)(0x80 | (codigo & 0x3f));
        tamanho = 4;
    }
    if (tamanho >= capacidade || *usados > capacidade - tamanho - 1) {
        return 0;
    }
    memcpy(destino + *usados, bytes, tamanho);
    *usados += tamanho;
    return 1;
}

static int json_ler_string(const char **cursor, char *destino,
                           size_t capacidade)
{
    const char *p = NULL;
    size_t usados = 0;

    if (cursor == NULL || *cursor == NULL || destino == NULL || capacidade == 0 ||
        **cursor != '"') {
        return 0;
    }
    p = *cursor + 1;
    while (*p != '\0' && *p != '"') {
        unsigned char caractere = (unsigned char)*p++;

        if (caractere == '\\') {
            unsigned int codigo = 0;

            switch (*p++) {
            case '"': codigo = '"'; break;
            case '\\': codigo = '\\'; break;
            case '/': codigo = '/'; break;
            case 'b': codigo = '\b'; break;
            case 'f': codigo = '\f'; break;
            case 'n': codigo = '\n'; break;
            case 'r': codigo = '\r'; break;
            case 't': codigo = '\t'; break;
            case 'u':
                if (!json_ler_hex4(&p, &codigo)) {
                    destino[0] = '\0';
                    return 0;
                }
                if (codigo >= 0xd800 && codigo <= 0xdbff) {
                    unsigned int baixo = 0;

                    if (p[0] != '\\' || p[1] != 'u') {
                        destino[0] = '\0';
                        return 0;
                    }
                    p += 2;
                    if (!json_ler_hex4(&p, &baixo) || baixo < 0xdc00 ||
                        baixo > 0xdfff) {
                        destino[0] = '\0';
                        return 0;
                    }
                    codigo = 0x10000 + ((codigo - 0xd800) << 10) +
                             (baixo - 0xdc00);
                }
                break;
            default:
                destino[0] = '\0';
                return 0;
            }
            if (!json_anexar_utf8(destino, capacidade, &usados, codigo)) {
                destino[0] = '\0';
                return 0;
            }
        } else {
            if (caractere < 0x20 || usados + 1 >= capacidade) {
                destino[0] = '\0';
                return 0;
            }
            destino[usados++] = (char)caractere;
        }
    }
    if (*p != '"') {
        destino[0] = '\0';
        return 0;
    }
    destino[usados] = '\0';
    *cursor = p + 1;
    return 1;
}

/* Le nome e tick de um brain.json simples. Devolve 1 se achou o tick. */
static int ler_brain_json(const char *caminho, char *nome, size_t nome_tamanho,
                          unsigned long *tick)
{
    FILE *f = NULL;
    char conteudo[2048];
    size_t lidos = 0;
    char *p = NULL;
    const char *cursor = NULL;

    if (caminho == NULL || tick == NULL) {
        return 0;
    }
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0;
    }
    lidos = fread(conteudo, 1, sizeof conteudo - 1, f);
    fclose(f);
    conteudo[lidos] = '\0';
    p = strstr(conteudo, "\"tick\"");
    if (p == NULL) {
        return 0;
    }
    p = strchr(p, ':');
    if (p == NULL || sscanf(p + 1, "%lu", tick) != 1) {
        return 0;
    }
    if (nome != NULL && nome_tamanho > 0) {
        p = strstr(conteudo, "\"nome\"");
        if (p != NULL) {
            p = strchr(p, ':');
            if (p == NULL) {
                return 0;
            }
            cursor = p + 1;
            while (isspace((unsigned char)*cursor)) {
                cursor++;
            }
            if (!json_ler_string(&cursor, nome, nome_tamanho)) {
                return 0;
            }
        }
    }
    return 1;
}

static int checkpoint_add_memory(size_t *bytes, size_t count, size_t item_size)
{
    size_t component;

    if (bytes == NULL || (item_size != 0 && count > SIZE_MAX / item_size)) {
        return 0;
    }
    component = count * item_size;
    if (component > SIZE_MAX - *bytes) {
        return 0;
    }
    *bytes += component;
    return 1;
}

static int checkpoint_adaptive_resources_ok(const Brain *brain,
                                            const NeuralNetwork *old_language,
                                            const NeuralNetwork *old_adaptive,
                                            const NeuralNetwork *new_language,
                                            const NeuralNetwork *new_adaptive,
                                            const Lexicon *new_lexicon,
                                            const SemanticMemory *new_semmem,
                                            const EpisodicMemory *new_episodes,
                                            const SemanticNet *new_semnet,
                                            unsigned int new_bindings)
{
    const NeuralRegion *regions[4];
    size_t neurons = 0;
    size_t synapses = 0;
    size_t bytes;
    int r;

    if (brain == NULL || new_language == NULL || new_adaptive == NULL ||
        new_lexicon == NULL || new_semmem == NULL || new_episodes == NULL ||
        new_semnet == NULL) {
        return 0;
    }
    regions[0] = brain->cognitive;
    regions[1] = brain->linguistic;
    regions[2] = brain->memory_region;
    regions[3] = brain->adaptive;
    for (r = 0; r < 4; r++) {
        unsigned int i;
        const NeuralRegion *region = regions[r];

        if (region == NULL) {
            continue;
        }
        for (i = 0; i < region->network_count; i++) {
            const NeuralNetwork *net = region->networks[i];

            if (net == NULL || net == old_language || net == old_adaptive) {
                continue;
            }
            if ((size_t)net->neuron_count > SIZE_MAX - neurons ||
                (size_t)net->synapse_count > SIZE_MAX - synapses) {
                return 0;
            }
            neurons += (size_t)net->neuron_count;
            synapses += (size_t)net->synapse_count;
        }
    }
    if ((size_t)new_language->neuron_count > SIZE_MAX - neurons ||
        (size_t)new_language->synapse_count > SIZE_MAX - synapses) {
        return 0;
    }
    neurons += (size_t)new_language->neuron_count;
    synapses += (size_t)new_language->synapse_count;
    if ((size_t)new_adaptive->neuron_count > SIZE_MAX - neurons ||
        (size_t)new_adaptive->synapse_count > SIZE_MAX - synapses) {
        return 0;
    }
    neurons += (size_t)new_adaptive->neuron_count;
    synapses += (size_t)new_adaptive->synapse_count;
    if (neurons > brain->limits.max_neurons ||
        synapses > brain->limits.max_synapses) {
        return 0;
    }
    bytes = 0;
    if (!checkpoint_add_memory(&bytes, neurons, sizeof(Neuron)) ||
        !checkpoint_add_memory(&bytes, synapses, sizeof(Synapse)) ||
        !checkpoint_add_memory(&bytes, lexicon_count(new_lexicon),
                               sizeof(WordEntry)) ||
        !checkpoint_add_memory(&bytes, semmem_count(new_semmem),
                               sizeof(Fact)) ||
        !checkpoint_add_memory(&bytes, episodic_count(new_episodes),
                               sizeof(Episode)) ||
        !checkpoint_add_memory(&bytes, assoc_count(brain->assoc),
                               sizeof(Association)) ||
        !checkpoint_add_memory(&bytes, semnet_concept_count(new_semnet),
                               sizeof(Concept)) ||
        !checkpoint_add_memory(&bytes, semnet_relation_count(new_semnet),
                               sizeof(Relation)) ||
        !checkpoint_add_memory(&bytes, experience_count(brain->experiences),
                               300u) ||
        !checkpoint_add_memory(&bytes, new_bindings,
                               sizeof(TokenBinding))) {
        return 0;
    }
    return (double)bytes / (1024.0 * 1024.0) <
           (double)brain->limits.max_ram_mb;
}

/* Implementação interna: o chamador já mantém brain->lock. */
int checkpoint_load_locked(Brain *brain, const char *dir)
{
    char caminho_rede[512];
    char caminho_vocab[512];
    char caminho_json[512];
    Lexicon *novo_lexico = NULL;
    NeuralNetwork *nova_rede = NULL;
    NeuralNetwork *nova_adaptativa = NULL;
    NeuralNetwork *linguistica_antiga = NULL;
    NeuralNetwork *adaptativa_antiga = NULL;
    SemanticNet *nova_semnet = NULL;
    SemanticMemory *nova_semmem = NULL;
    EpisodicMemory *novos_episodios = NULL;
    TokenBinding *novos_bindings = NULL;
    unsigned int novos_bindings_count = 0;
    unsigned int adaptativa_index = 0;
    unsigned int max_network_neurons = 0;
    unsigned int max_network_synapses = 0;
    int encontrou_adaptativa = 0;
    Brain conhecimento_novo = {0};
    char nome[64];
    unsigned long tick = 0;
    unsigned int i;

    if (brain == NULL || dir == NULL || brain->learning == NULL ||
        brain->adaptive == NULL) {
        return 0;
    }
    if (brain->linguistic == NULL || brain->linguistic->network_count == 0 ||
        brain->linguistic->networks[0] == NULL ||
        brain->learning->net == NULL) {
        return 0;
    }
    linguistica_antiga = brain->linguistic->networks[0];
    adaptativa_antiga = brain->learning->net;
    for (i = 0; i < brain->adaptive->network_count; i++) {
        if (brain->adaptive->networks[i] == adaptativa_antiga) {
            adaptativa_index = i;
            encontrou_adaptativa = 1;
            break;
        }
    }
    if (!encontrou_adaptativa || adaptativa_antiga->id != 9) {
        return 0;
    }
    if (!juntar_caminho(caminho_rede, sizeof caminho_rede, dir,
                        "networks.bin") ||
        !juntar_caminho(caminho_vocab, sizeof caminho_vocab, dir,
                        "vocabulary.txt") ||
        !juntar_caminho(caminho_json, sizeof caminho_json, dir,
                        "brain.json")) {
        return 0;
    }
    if (!checkpoint_network_budget(brain, linguistica_antiga,
                                   adaptativa_antiga, NULL,
                                   &max_network_neurons,
                                   &max_network_synapses)) {
        return 0;
    }

    /* Todo o estado novo e preparado fora do cerebro em uso. */
    novo_lexico = vocabulary_storage_load(caminho_vocab);
    if (novo_lexico == NULL) {
        return 0;
    }
    nova_rede = neural_storage_load_limited(caminho_rede,
                                            max_network_neurons,
                                            max_network_synapses);
    if (nova_rede == NULL ||
        !checkpoint_network_budget(brain, linguistica_antiga,
                                   adaptativa_antiga, nova_rede,
                                   &max_network_neurons,
                                   &max_network_synapses)) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        return 0;
    }
    nome[0] = '\0';
    if (!ler_brain_json(caminho_json, nome, sizeof nome, &tick)) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        return 0;
    }

    nova_semnet = semnet_create();
    nova_semmem = semmem_create();
    novos_episodios = episodic_create();
    if (nova_semnet == NULL || nova_semmem == NULL ||
        novos_episodios == NULL) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        semnet_destroy(nova_semnet);
        semmem_destroy(nova_semmem);
        episodic_destroy(novos_episodios);
        return 0;
    }
    conhecimento_novo.semnet = nova_semnet;
    conhecimento_novo.semmem = nova_semmem;
    conhecimento_novo.episodic = novos_episodios;
    if (!carregar_conhecimento(&conhecimento_novo, dir) ||
        !carregar_estado_adaptativo(dir, &nova_adaptativa,
                                    &novos_bindings,
                                    &novos_bindings_count,
                                    max_network_neurons,
                                    max_network_synapses) ||
        nova_adaptativa->id != 9 ||
        !checkpoint_adaptive_resources_ok(brain, linguistica_antiga,
                                          adaptativa_antiga, nova_rede,
                                          nova_adaptativa, novo_lexico,
                                          nova_semmem, novos_episodios,
                                          nova_semnet, novos_bindings_count)) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        network_destroy(nova_adaptativa);
        free(novos_bindings);
        semnet_destroy(nova_semnet);
        semmem_destroy(nova_semmem);
        episodic_destroy(novos_episodios);
        return 0;
    }

    /* Troca o motor/rede/mapeamento antes de qualquer outra mutacao; apos
     * validar o estado, o restante do commit nao possui operacoes que falham. */
    if (!learning_engine_replace_content_state(brain->learning,
                                                nova_adaptativa,
                                                novos_bindings,
                                                novos_bindings_count)) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        network_destroy(nova_adaptativa);
        free(novos_bindings);
        semnet_destroy(nova_semnet);
        semmem_destroy(nova_semmem);
        episodic_destroy(novos_episodios);
        return 0;
    }
    brain->adaptive->networks[adaptativa_index] = nova_adaptativa;
    nova_adaptativa = NULL;
    novos_bindings = NULL; /* agora pertence ao LearningEngine */
    network_destroy(adaptativa_antiga);

    /* Troca o lexico e atualiza quem apontava para o antigo. */
    lexicon_destroy(brain->lexicon);
    brain->lexicon = novo_lexico;
    if (brain->wordgen != NULL) {
        brain->wordgen->lex = novo_lexico;
        wordgen_collect(brain->wordgen);
    }
    if (brain->autoreg != NULL) {
        brain->autoreg->lex = novo_lexico;
    }

    /* Troca a rede linguistica principal dentro da regiao. */
    network_destroy(brain->linguistic->networks[0]);
    brain->linguistic->networks[0] = nova_rede;

    /* Conhecimento carregado substitui, em vez de acumular com o antigo. */
    semnet_destroy(brain->semnet);
    semmem_destroy(brain->semmem);
    episodic_destroy(brain->episodic);
    brain->semnet = nova_semnet;
    brain->semmem = nova_semmem;
    brain->episodic = novos_episodios;

    if (nome[0] != '\0') {
        snprintf(brain->name, sizeof brain->name, "%s", nome);
    }
    brain->tick = tick;
    checkpoint_reconstruir_bigramas(brain);
    return 1;
}

int checkpoint_load(Brain *brain, const char *dir)
{
    int ok = 0;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    pthread_mutex_lock(&brain->lock);
    ok = checkpoint_load_locked(brain, dir);
    pthread_mutex_unlock(&brain->lock);
    return ok;
}
