/* checkpoint.c - Checkpoints do cerebro inteiro (Etapa 10).
 * Salva no diretorio:
 *   networks.bin   - rede linguistica principal (binario versionado)
 *   vocabulary.txt - lexico (texto, uma palavra por linha)
 *   facts.txt      - fatos da memoria semantica (um por linha)
 *   episodes.txt   - episodios da memoria episodica (um por linha)
 *   concepts.txt   - conceitos da rede semantica (um por linha)
 *   relations.txt  - relacoes entre conceitos (uma por linha)
 *   brain.json     - nome, tick e contagens
 * O diretorio e criado se nao existir. O load le os mesmos arquivos
 * e restaura lexico, rede linguistica, fatos, episodios, conceitos,
 * relacoes, nome e tick. Arquivos de conhecimento ausentes (checkpoints
 * antigos) sao ignorados sem erro.
 * Em pt-BR. */
#include "storage/checkpoint.h"

#include "core/brain.h"
#include "language/autoregressive.h"
#include "language/lexical_network.h"
#include "language/semantic_network.h"
#include "memory/distributed_memory.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "storage/neural_storage.h"
#include "storage/vocabulary_storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

/* Garante que o diretorio existe (cria se preciso). Devolve 1 se ok.
 * Estilo mkdir -p: cria cada componente pai que faltar. Sem isso,
 * salvar num caminho cujo pai nao existe (ex.: /tmp inexistente ou
 * sem gravacao no Termux) falhava com ENOENT e derrubava o save
 * inteiro. EEXIST em um componente e tolerado; se no fim o caminho
 * nao for um diretorio, devolve 0. */
static int garantir_diretorio(const char *dir)
{
    struct stat st;
    char copia[1024];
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

/* Monta "dir/arquivo" em destino. */
static void juntar_caminho(char *destino, size_t destino_tamanho,
                           const char *dir, const char *arquivo)
{
    snprintf(destino, destino_tamanho, "%s/%s", dir, arquivo);
}

/* Salva os fatos semanticos em facts.txt (um por linha). */
static void salvar_fatos(Brain *brain, const char *dir)
{
    char caminho[512];
    FILE *f = NULL;
    unsigned int i = 0;

    juntar_caminho(caminho, sizeof caminho, dir, "facts.txt");
    f = fopen(caminho, "w");
    if (f == NULL || brain->semmem == NULL) {
        if (f != NULL) {
            fclose(f);
        }
        return;
    }
    for (i = 0; i < brain->semmem->count; i++) {
        Fact *fato = &brain->semmem->facts[i];
        fprintf(f, "%s|%s|%s|%.3f\n", fato->subject, fato->relation,
                fato->object, (double)fato->confidence);
    }
    fclose(f);
}

/* Salva os episodios em episodes.txt (um por linha). */
static void salvar_episodios(Brain *brain, const char *dir)
{
    char caminho[512];
    FILE *f = NULL;
    unsigned int i = 0;

    juntar_caminho(caminho, sizeof caminho, dir, "episodes.txt");
    f = fopen(caminho, "w");
    if (f == NULL || brain->episodic == NULL) {
        if (f != NULL) {
            fclose(f);
        }
        return;
    }
    for (i = 0; i < brain->episodic->count; i++) {
        Episode *ep = &brain->episodic->episodes[i];
        fprintf(f, "%lu|%.3f|%s\n", ep->tick, (double)ep->importance,
                ep->text);
    }
    fclose(f);
}

/* Salva conceitos e relacoes da rede semantica. */
static void salvar_conceitos(Brain *brain, const char *dir)
{
    char caminho[512];
    FILE *f = NULL;
    unsigned int i = 0;

    if (brain->semnet == NULL) {
        return;
    }
    juntar_caminho(caminho, sizeof caminho, dir, "concepts.txt");
    f = fopen(caminho, "w");
    if (f != NULL) {
        for (i = 0; i < brain->semnet->concept_count; i++) {
            fprintf(f, "%s\n", brain->semnet->concepts[i].name);
        }
        fclose(f);
    }
    juntar_caminho(caminho, sizeof caminho, dir, "relations.txt");
    f = fopen(caminho, "w");
    if (f != NULL) {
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
            fprintf(f, "%s|%s|%d|%.3f\n", de, para, rel->type,
                    (double)rel->strength);
        }
        fclose(f);
    }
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

/* Repara fatos com o objeto truncado (definida abaixo, depois de
 * carregar_conhecimento, que a chama). */
static void reparar_fatos_malformados(Brain *brain);

/* Carrega fatos, episodios, conceitos e relacoes (arquivos opcionais). */
static void carregar_conhecimento(Brain *brain, const char *dir)
{
    char caminho[512];
    char linha[512];
    FILE *f = NULL;
    char *campos[4];

    /* Conceitos primeiro, para as relacoes acharem os ids. */
    juntar_caminho(caminho, sizeof caminho, dir, "concepts.txt");
    f = fopen(caminho, "r");
    if (f != NULL) {
        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (linha[0] != '\0') {
                semnet_add_concept(brain->semnet, linha);
            }
        }
        fclose(f);
    }
    juntar_caminho(caminho, sizeof caminho, dir, "relations.txt");
    f = fopen(caminho, "r");
    if (f != NULL) {
        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (dividir_campos(linha, campos, 4) == 4) {
                semnet_add_relation(brain->semnet, campos[0], campos[1],
                                    atoi(campos[2]), (float)atof(campos[3]));
            }
        }
        fclose(f);
    }
    juntar_caminho(caminho, sizeof caminho, dir, "facts.txt");
    f = fopen(caminho, "r");
    if (f != NULL) {
        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (dividir_campos(linha, campos, 4) == 4) {
                semmem_add_fact(brain->semmem, campos[0], campos[1],
                                campos[2], (float)atof(campos[3]));
            }
        }
        fclose(f);
    }
    juntar_caminho(caminho, sizeof caminho, dir, "episodes.txt");
    f = fopen(caminho, "r");
    if (f != NULL) {
        while (fgets(linha, sizeof linha, f) != NULL) {
            linha[strcspn(linha, "\r\n")] = '\0';
            if (dividir_campos(linha, campos, 3) == 3) {
                episodic_add(brain->episodic, campos[2],
                             (unsigned long)atol(campos[0]),
                             (float)atof(campos[1]));
            }
        }
        fclose(f);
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
 * salvos. O checkpoint NAO salva os bigramas (networks.bin v1 nao
 * tem esse dado): sem isso, um cerebro carregado teria o preditor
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

/* Salva um checkpoint completo do cerebro no diretorio dir.
 * Devolve 1 se ok. */
int checkpoint_save(Brain *brain, const char *dir)
{
    char caminho_rede[512];
    char caminho_vocab[512];
    char caminho_json[512];
    FILE *f = NULL;
    NeuralNetwork *rede = NULL;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    if (!garantir_diretorio(dir)) {
        return 0;
    }
    juntar_caminho(caminho_rede, sizeof caminho_rede, dir, "networks.bin");
    juntar_caminho(caminho_vocab, sizeof caminho_vocab, dir,
                   "vocabulary.txt");
    juntar_caminho(caminho_json, sizeof caminho_json, dir, "brain.json");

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
    if (!vocabulary_storage_save(brain->lexicon, caminho_vocab)) {
        return 0;
    }
    salvar_fatos(brain, dir);
    salvar_episodios(brain, dir);
    salvar_conceitos(brain, dir);
    f = fopen(caminho_json, "w");
    if (f == NULL) {
        return 0;
    }
    fprintf(f, "{\n");
    fprintf(f, "  \"nome\": \"%s\",\n", brain->name);
    fprintf(f, "  \"tick\": %lu,\n", brain->tick);
    fprintf(f, "  \"palavras\": %u,\n", lexicon_count(brain->lexicon));
    fprintf(f, "  \"conceitos\": %u,\n",
            semnet_concept_count(brain->semnet));
    fprintf(f, "  \"relacoes\": %u,\n",
            semnet_relation_count(brain->semnet));
    fprintf(f, "  \"episodios\": %u,\n", episodic_count(brain->episodic));
    fprintf(f, "  \"fatos\": %u,\n", semmem_count(brain->semmem));
    fprintf(f, "  \"padroes\": %u\n", distmem_count(brain->distmem));
    fprintf(f, "}\n");
    if (fclose(f) != 0) {
        return 0;
    }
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
            if (p != NULL) {
                p = strchr(p, '"');
                if (p != NULL) {
                    const char *inicio = p + 1;
                    const char *fim = strchr(inicio, '"');

                    if (fim != NULL && (size_t)(fim - inicio) < nome_tamanho) {
                        memcpy(nome, inicio, (size_t)(fim - inicio));
                        nome[fim - inicio] = '\0';
                    }
                }
            }
        }
    }
    return 1;
}

/* Carrega um checkpoint do diretorio dir para o cerebro.
 * Devolve 1 se ok. */
int checkpoint_load(Brain *brain, const char *dir)
{
    char caminho_rede[512];
    char caminho_vocab[512];
    char caminho_json[512];
    Lexicon *novo_lexico = NULL;
    NeuralNetwork *nova_rede = NULL;
    char nome[64];
    unsigned long tick = 0;
    int achou_rede = 0;

    if (brain == NULL || dir == NULL) {
        return 0;
    }
    juntar_caminho(caminho_rede, sizeof caminho_rede, dir, "networks.bin");
    juntar_caminho(caminho_vocab, sizeof caminho_vocab, dir,
                   "vocabulary.txt");
    juntar_caminho(caminho_json, sizeof caminho_json, dir, "brain.json");

    /* Primeiro o lexico: se falhar, nada e alterado. */
    novo_lexico = vocabulary_storage_load(caminho_vocab);
    if (novo_lexico == NULL) {
        return 0;
    }
    nova_rede = neural_storage_load(caminho_rede);
    if (nova_rede == NULL) {
        lexicon_destroy(novo_lexico);
        return 0;
    }
    nome[0] = '\0';
    if (!ler_brain_json(caminho_json, nome, sizeof nome, &tick)) {
        lexicon_destroy(novo_lexico);
        network_destroy(nova_rede);
        return 0;
    }

    /* Troca o lexico e atualiza quem apontava para o antigo. */
    lexicon_destroy(brain->lexicon);
    brain->lexicon = novo_lexico;
    if (brain->wordgen != NULL) {
        brain->wordgen->lex = novo_lexico;
    }
    if (brain->autoreg != NULL) {
        brain->autoreg->lex = novo_lexico;
    }

    /* Troca a rede linguistica principal dentro da regiao. */
    if (brain->linguistic != NULL && brain->linguistic->network_count > 0) {
        network_destroy(brain->linguistic->networks[0]);
        brain->linguistic->networks[0] = nova_rede;
        achou_rede = 1;
    }
    if (!achou_rede) {
        network_destroy(nova_rede);
        return 0;
    }
    if (nome[0] != '\0') {
        snprintf(brain->name, sizeof brain->name, "%s", nome);
    }
    brain->tick = tick;
    carregar_conhecimento(brain, dir);
    return 1;
}
