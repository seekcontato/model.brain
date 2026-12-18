/* autonomous_learning.c - Aprendizado autonomo do Cerebro Neural.
 * Implementacao conforme learning/autonomous_learning.h.
 * Em pt-BR. */
#include "learning/autonomous_learning.h"

#include "language/semantic_network.h"
#include "language/text_polarity.h"
#include "language/utf8_util.h"
#include "learning/knowledge_gap.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

/* Tamanho maximo de uma frase acumulada durante a leitura. Frases
 * maiores sao truncadas (o resto ate o terminador e descartado). */
#define FRASE_TAMANHO_MAX 2048
/* Tamanho do bloco de leitura de arquivos. */
#define BLOCO_LEITURA 4096

/* ---------- Utilidades de texto ---------- */

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8). Mesmo criterio do dialogo. */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* 1 se o byte e uma letra de verdade (sem digitos). */
static int eh_letra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80;
}

/* Remove um caractere UTF-8 cortado no fim da string (se houver). */
static void cortar_utf8_incompleto(char *s)
{
    size_t n = strlen(s);
    size_t i = n;
    unsigned char lead = 0;
    int need = 0;

    if (n == 0) {
        return;
    }
    while (i > 0 && ((unsigned char)s[i - 1] & 0xC0) == 0x80) {
        i--;
    }
    if (i == 0) {
        return;
    }
    lead = (unsigned char)s[i - 1];
    need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (need > 1 && n - (i - 1) < (size_t)need) {
        s[i - 1] = '\0';
    }
}

/* Divide a frase em palavras (ASCII em minusculas; bytes UTF-8 preservados).
 * Devolve a quantidade. */
int auto_tokenizar(const char *frase, char tokens[][64], int max_tokens)
{
    int total = 0;
    const char *p = frase;

    if (frase == NULL) {
        return 0;
    }
    while (*p != '\0' && total < max_tokens) {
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
        cortar_utf8_incompleto(buf);
        if (n > 0) {
            snprintf(tokens[total], 64, "%s", buf);
            total++;
        }
    }
    return total;
}

/* O extrator atual nao representa polaridade. Qualquer marcador lexical
 * conhecido impede, conservadoramente, extração afirmativa e fechamento de
 * lacunas. */
int auto_frase_contem_negacao(const char *frase)
{
    return language_text_has_negation_marker(frase);
}

/* 1 se a palavra e um artigo. */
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

/* 1 se a palavra e "de" ou uma contracao (da, do, das, dos). */
static int eh_preposicao_de(const char *palavra)
{
    return strcmp(palavra, "de") == 0 || strcmp(palavra, "da") == 0 ||
           strcmp(palavra, "do") == 0 || strcmp(palavra, "das") == 0 ||
           strcmp(palavra, "dos") == 0;
}

/* 1 se a palavra tem conteudo para associacao (nao e stopword). */
int auto_eh_palavra_conteudo(const char *palavra)
{
    static const char *stopwords[] = {
        "o", "a", "os", "as", "um", "uma", "uns", "umas",
        "de", "da", "do", "das", "dos", "em", "no", "na", "nos", "nas",
        "por", "pelo", "pela", "pelos", "pelas", "para", "com", "sem",
        "que", "qual", "como", "onde", "quando", "quem", "é", "são",
        "e", "ou", "mas", "se", "não", "muito", "mais", "sobre",
        NULL
    };
    int i = 0;

    if (strlen(palavra) < 3) {
        return 0;
    }
    for (i = 0; stopwords[i] != NULL; i++) {
        if (strcmp(palavra, stopwords[i]) == 0) {
            return 0;
        }
    }
    return 1;
}

/* Junta os tokens de inicio (inclusivo) a fim (exclusivo) com espacos. */
static void juntar_tokens(char tokens[][64], int inicio, int fim,
                          char *dst, size_t dst_size)
{
    int i = 0;
    size_t usado = 0;

    if (dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    for (i = inicio; i < fim; i++) {
        size_t tam = strlen(tokens[i]);

        if (usado > 0 && usado + 1 < dst_size) {
            dst[usado++] = ' ';
            dst[usado] = '\0';
        }
        if (usado + tam >= dst_size) {
            tam = dst_size - usado - 1;
        }
        memcpy(dst + usado, tokens[i], tam);
        usado += tam;
        dst[usado] = '\0';
        if (usado + 1 >= dst_size) {
            break;
        }
    }
    cortar_utf8_incompleto(dst);
}

/* As siglas só viram aliases por uma declaração afirmativa exata. A forma
 * aceita é um token de alias, “é sigla de” e um nome de destino de 1–2 tokens. */
static int extrair_fato_sigla_de(const char *frase, char tokens[][64],
                                 int ntok, int interrogativa, AutoFato *fato)
{
    size_t tamanho_objeto = 0;

    if (frase == NULL || tokens == NULL || fato == NULL || interrogativa ||
        (ntok != 5 && ntok != 6) || eh_artigo(tokens[0]) ||
        utf8_casecmp(tokens[1], "é") != 0 ||
        strcmp(tokens[2], "sigla") != 0 || strcmp(tokens[3], "de") != 0) {
        return 0;
    }
    /* auto_tokenizar limita cada palavra a 63 bytes; rejeita entrada que
     * pudesse ter sido truncada antes de reconhecer a relação. */
    {
        const unsigned char *p = (const unsigned char *)frase;
        size_t tamanho_palavra = 0;

        while (*p != '\0') {
            if (eh_letra_palavra(*p)) {
                tamanho_palavra++;
                if (tamanho_palavra >= sizeof tokens[0]) {
                    return 0;
                }
            } else {
                tamanho_palavra = 0;
            }
            p++;
        }
    }
    tamanho_objeto = strlen(tokens[4]);
    if (ntok == 6) {
        tamanho_objeto += 1 + strlen(tokens[5]);
    }
    if (strlen(tokens[0]) >= sizeof fato->subject ||
        tamanho_objeto >= sizeof fato->object) {
        return 0;
    }
    memcpy(fato->subject, tokens[0], strlen(tokens[0]) + 1);
    snprintf(fato->relation, sizeof fato->relation, "%s",
             SEMANTIC_RELATION_COUNTRY_ALIAS);
    juntar_tokens(tokens, 4, ntok, fato->object, sizeof fato->object);
    fato->subject_type = SEMANTIC_ENTITY_UNKNOWN;
    return fato->subject[0] != '\0' && fato->object[0] != '\0';
}

/* Estrutura sintática mínima do sujeito de uma declaração tipada. Mantém a
 * forma simples e aceita os padrões bare de dois tokens ou "X de Y"; não
 * consulta nome, capitalização ou léxico. */
static int inicio_sujeito_tipavel(char tokens[][64], int limite,
                                  int *inicio, int *composto)
{
    int primeiro = 0;

    if (inicio != NULL) {
        *inicio = 0;
    }
    if (composto != NULL) {
        *composto = 0;
    }
    if (tokens == NULL || inicio == NULL || composto == NULL || limite <= 0) {
        return 0;
    }
    while (primeiro < limite && eh_artigo(tokens[primeiro])) {
        primeiro++;
    }
    if (limite - primeiro == 1 &&
        strlen(tokens[primeiro]) < sizeof tokens[primeiro] - 1) {
        *inicio = primeiro;
        return 1;
    }
    /* Uma declaração direta pode tipar um nome bare de dois tokens, como
     * "Buenos Aires". Exige exatamente os dois tokens e não remove artigo. */
    if (primeiro == 0 && limite == 2 && !eh_artigo(tokens[0]) &&
        !eh_artigo(tokens[1]) && !eh_preposicao_de(tokens[0]) &&
        !eh_preposicao_de(tokens[1]) &&
        strlen(tokens[0]) < sizeof tokens[0] - 1 &&
        strlen(tokens[1]) < sizeof tokens[1] - 1 &&
        strlen(tokens[0]) + 1 + strlen(tokens[1]) <
            sizeof ((AutoFato *)0)->subject) {
        *inicio = 0;
        *composto = 1;
        return 1;
    }
    /* Evita que o "de" interno de Rio de Janeiro também seja extraído como
     * relação (rio, de, janeiro). Frases com artigo, cláusula ou outra forma
     * composta seguem Unknown até haver parser sintático mais amplo. */
    if (primeiro == 0 && limite == 3 &&
        strcmp(tokens[1], "de") == 0 && !eh_artigo(tokens[0]) &&
        !eh_artigo(tokens[2]) &&
        strlen(tokens[0]) < sizeof tokens[0] - 1 &&
        strlen(tokens[2]) < sizeof tokens[2] - 1 &&
        strlen(tokens[0]) + 1 + strlen(tokens[1]) + 1 +
                strlen(tokens[2]) < sizeof ((AutoFato *)0)->subject) {
        *inicio = 0;
        *composto = 1;
        return 1;
    }
    return 0;
}

/* Reconhece somente declarações afirmativas, exatas e sem inferência lexical. */
static SemanticEntityType tipo_declarado(const char *relation,
                                        const char *object)
{
    if (relation == NULL || object == NULL ||
        utf8_casecmp(relation, "é") != 0) {
        return SEMANTIC_ENTITY_UNKNOWN;
    }
    if (utf8_casecmp(object, "cidade") == 0 ||
        utf8_casecmp(object, "uma cidade") == 0) {
        return SEMANTIC_ENTITY_CITY;
    }
    if (utf8_casecmp(object, "país") == 0 ||
        utf8_casecmp(object, "um país") == 0) {
        return SEMANTIC_ENTITY_COUNTRY;
    }
    return SEMANTIC_ENTITY_UNKNOWN;
}

/* ---------- Extracao de fatos ---------- */

/* Primeiro token antes de limite que nao e artigo; "" se nao houver. */
static void primeiro_sujeito(char tokens[][64], int limite,
                             char *dst, size_t dst_size)
{
    int j = 0;

    dst[0] = '\0';
    for (j = 0; j < limite; j++) {
        if (!eh_artigo(tokens[j])) {
            snprintf(dst, dst_size, "%s", tokens[j]);
            return;
        }
    }
}

/* Extrai os fatos de uma frase: no maximo 2 (o fato principal "X e Y"
/"X sao Y" e, quando houver, um fato "X de Y"). Devolve a quantidade.
 * So registra o que esta escrito: sujeito, relacao e objeto vem da
 * propria frase, sem completar nem inventar nada. */
int auto_extrair_fatos(const char *frase, AutoFato *fatos,
                       int max_fatos)
{
    char tokens[32][64];
    int ntok = 0;
    int conector = -1;
    int total = 0;
    int i = 0;
    int interrogativa = 0;
    int inicio_sujeito = 0;
    int sujeito_tipavel = 0;
    int sujeito_composto_tipado = 0;

    if (frase == NULL || fatos == NULL || max_fatos <= 0) {
        return 0;
    }
    /* A pergunta continua extraível para o diálogo, mas não recebe tipo. */
    interrogativa = strchr(frase, '?') != NULL;
    if (auto_frase_contem_negacao(frase)) {
        return 0;
    }
    ntok = auto_tokenizar(frase, tokens, 32);
    if (ntok < 3) {
        return 0;
    }
    if (!interrogativa && max_fatos >= 1 &&
        extrair_fato_sigla_de(frase, tokens, ntok, interrogativa, &fatos[0])) {
        return 1;
    }
    /* Relação estrutural explicitamente transitiva: "X faz parte de Y".
     * Aceita a forma plural e contrações (do/da/dos/das); não transforma
     * o "de" genérico em transitivo. */
    for (i = 1; i + 3 < ntok; i++) {
        int inicio_sujeito = 0;
        int inicio_objeto = i + 3;
        const char *verbo = tokens[i];

        if ((strcmp(verbo, "faz") != 0 && strcmp(verbo, "fazem") != 0) ||
            strcmp(tokens[i + 1], "parte") != 0 ||
            !eh_preposicao_de(tokens[i + 2])) {
            continue;
        }
        while (inicio_sujeito < i && eh_artigo(tokens[inicio_sujeito])) {
            inicio_sujeito++;
        }
        while (inicio_objeto < ntok && eh_artigo(tokens[inicio_objeto])) {
            inicio_objeto++;
        }
        if (inicio_sujeito >= i || inicio_objeto >= ntok ||
            max_fatos < 1) {
            return 0;
        }
        juntar_tokens(tokens, inicio_sujeito, i, fatos[0].subject,
                      sizeof fatos[0].subject);
        juntar_tokens(tokens, inicio_objeto, ntok, fatos[0].object,
                      sizeof fatos[0].object);
        snprintf(fatos[0].relation, sizeof fatos[0].relation,
                 "faz parte de");
        fatos[0].subject_type = SEMANTIC_ENTITY_UNKNOWN;
        if (fatos[0].subject[0] != '\0' && fatos[0].object[0] != '\0') {
            return 1;
        }
        return 0;
    }
    for (i = 0; i < ntok; i++) {
        if (utf8_casecmp(tokens[i], "é") == 0 ||
            utf8_casecmp(tokens[i], "são") == 0) {
            conector = i;
            break;
        }
    }
    if (conector > 0 && conector < ntok - 1) {
        juntar_tokens(tokens, conector + 1, ntok, fatos[total].object,
                      sizeof fatos[total].object);
        snprintf(fatos[total].relation, sizeof fatos[total].relation,
                 "%s", tokens[conector]);
        {
            SemanticEntityType tipo = tipo_declarado(
                fatos[total].relation, fatos[total].object);

            sujeito_tipavel = tipo != SEMANTIC_ENTITY_UNKNOWN &&
                inicio_sujeito_tipavel(tokens, conector, &inicio_sujeito,
                                       &sujeito_composto_tipado);
            if (sujeito_tipavel) {
                juntar_tokens(tokens, inicio_sujeito, conector,
                              fatos[total].subject,
                              sizeof fatos[total].subject);
            } else {
                primeiro_sujeito(tokens, conector, fatos[total].subject,
                                 sizeof fatos[total].subject);
            }
            fatos[total].subject_type =
                !interrogativa && sujeito_tipavel
                    ? tipo
                    : SEMANTIC_ENTITY_UNKNOWN;
        }
        if (fatos[total].subject[0] != '\0' &&
            fatos[total].object[0] != '\0') {
            total++;
        }
        /* Fato "X de Y" quando o "de" aparece antes do conector:
         * "A capital da França é Paris" -> (capital, de, frança). */
        if (total < max_fatos && !sujeito_composto_tipado) {
            for (i = 0; i < conector; i++) {
                if (!eh_preposicao_de(tokens[i])) {
                    continue;
                }
                {
                    AutoFato *de = &fatos[total];

                    primeiro_sujeito(tokens, i, de->subject,
                                     sizeof de->subject);
                    /* Objeto: 1 ou 2 palavras entre o "de" e o
                     * conector; mais que isso vira ruido. */
                    if (conector - (i + 1) < 1 ||
                        conector - (i + 1) > 2) {
                        break;
                    }
                    juntar_tokens(tokens, i + 1, conector, de->object,
                                  sizeof de->object);
                    snprintf(de->relation, sizeof de->relation, "de");
                    de->subject_type = SEMANTIC_ENTITY_UNKNOWN;
                    if (de->subject[0] != '\0' &&
                        de->object[0] != '\0') {
                        total++;
                    }
                }
                break; /* so o primeiro "de" da frase */
            }
        }
        return total;
    }
    /* Sem "e"/"sao": tenta um fato "X de Y" simples, com objeto de
     * uma palavra so ("O livro de João"). */
    for (i = 1; i < ntok - 1 && total < max_fatos; i++) {
        if (!eh_preposicao_de(tokens[i])) {
            continue;
        }
        if (ntok - (i + 1) != 1) {
            break;
        }
        primeiro_sujeito(tokens, i, fatos[total].subject,
                         sizeof fatos[total].subject);
        snprintf(fatos[total].object, sizeof fatos[total].object, "%s",
                 tokens[ntok - 1]);
        snprintf(fatos[total].relation, sizeof fatos[total].relation,
                 "de");
        fatos[total].subject_type = SEMANTIC_ENTITY_UNKNOWN;
        if (fatos[total].subject[0] != '\0' &&
            fatos[total].object[0] != '\0') {
            total++;
        }
        break; /* so o primeiro "de" da frase */
    }
    return total;
}

/* Verifica primeiro os fatos lexicais genéricos. Lacunas tipadas ignoram esse
 * matcher e só podem fechar com o par relacional da mesma frase. */
int auto_check_gaps_for_facts(Brain *brain, const AutoFato *fatos,
                              int n_fatos)
{
    int resolvidas = 0;
    int i;

    if (brain == NULL || brain->gaps == NULL || fatos == NULL ||
        n_fatos <= 0) {
        return 0;
    }
    for (i = 0; i < n_fatos; i++) {
        resolvidas += gaps_check_fact(brain->gaps, fatos[i].subject,
                                      fatos[i].relation, fatos[i].object,
                                      brain->intentions);
    }
    for (i = 0; i < n_fatos; i++) {
        int j;

        if (strcmp(fatos[i].relation, "de") != 0) {
            continue;
        }
        for (j = 0; j < n_fatos; j++) {
            SemanticEntityType answer_type;
            SemanticEntityType context_type;

            if (strcmp(fatos[j].relation, "é") != 0 ||
                strcmp(fatos[i].subject, fatos[j].subject) != 0) {
                continue;
            }
            answer_type = semmem_entity_type(brain->semmem,
                                              fatos[j].object);
            context_type = semmem_entity_type(brain->semmem,
                                               fatos[i].object);
            resolvidas += gaps_check_typed_fact_pair(
                brain->gaps, fatos[i].subject, fatos[i].relation,
                fatos[i].object, context_type, fatos[j].subject,
                fatos[j].relation,
                answer_type, brain->intentions);
        }
    }
    return resolvidas;
}

/* ---------- Limites de seguranca ---------- */

/* Estimativa de RAM usada pelas estruturas que crescem com o
 * aprendizado, incluindo os mapeamentos persistentes token-neuronio. */
static double estimar_ram_mb(const Brain *brain, size_t neuronios,
                             size_t sinapses, size_t bindings)
{
    size_t bytes = 0;

    bytes += neuronios * sizeof(Neuron);
    bytes += sinapses * sizeof(Synapse);
    bytes += (size_t)lexicon_count(brain->lexicon) * sizeof(WordEntry);
    bytes += (size_t)semmem_count(brain->semmem) * sizeof(Fact);
    bytes += (size_t)episodic_count(brain->episodic) * sizeof(Episode);
    bytes += (size_t)assoc_count(brain->assoc) * sizeof(Association);
    bytes += (size_t)semnet_concept_count(brain->semnet) * sizeof(Concept);
    bytes += (size_t)semnet_relation_count(brain->semnet) * sizeof(Relation);
    bytes += (size_t)experience_count(brain->experiences) * 300;
    bytes += bindings * sizeof(TokenBinding);
    return (double)bytes / (1024.0 * 1024.0);
}

int auto_limites_crescimento_ok_locked(const Brain *brain,
                                      unsigned int novos_neuronios,
                                      unsigned int novas_sinapses,
                                      unsigned int novos_bindings,
                                      char *motivo, size_t motivo_tamanho)
{
    const NeuralRegion *regioes[4];
    size_t neuronios = 0;
    size_t sinapses = 0;
    size_t bindings = 0;
    double ram_mb;
    int r;

    if (motivo != NULL && motivo_tamanho > 0) {
        motivo[0] = '\0';
    }
    if (brain == NULL) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho, "cérebro nulo");
        }
        return 0;
    }
    if (!brain->permissions.allow_learning) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho,
                     "aprendizado desativado nas permissões");
        }
        return 0;
    }
    if ((novos_neuronios > 0 || novas_sinapses > 0 || novos_bindings > 0) &&
        !permissions_check_growth(&brain->permissions)) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho,
                     "crescimento neural desativado nas permissões");
        }
        return 0;
    }
    regioes[0] = brain->cognitive;
    regioes[1] = brain->linguistic;
    regioes[2] = brain->memory_region;
    regioes[3] = brain->adaptive;
    for (r = 0; r < 4; r++) {
        if (regioes[r] != NULL) {
            neuronios += (size_t)region_total_neurons(regioes[r]);
            sinapses += (size_t)region_total_synapses(regioes[r]);
        }
    }
    bindings = brain->learning != NULL
                   ? (size_t)brain->learning->binding_count
                   : 0;
    if ((size_t)novos_neuronios > SIZE_MAX - neuronios ||
        (size_t)novas_sinapses > SIZE_MAX - sinapses ||
        (size_t)novos_bindings > SIZE_MAX - bindings) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho, "crescimento excede os limites");
        }
        return 0;
    }
    neuronios += (size_t)novos_neuronios;
    sinapses += (size_t)novas_sinapses;
    bindings += (size_t)novos_bindings;
    if (neuronios > brain->limits.max_neurons) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho,
                     "limite de neurônios atingido (%zu de %u)",
                     neuronios, brain->limits.max_neurons);
        }
        return 0;
    }
    if (sinapses > brain->limits.max_synapses) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho,
                     "limite de sinapses atingido (%zu de %u)",
                     sinapses, brain->limits.max_synapses);
        }
        return 0;
    }
    ram_mb = estimar_ram_mb(brain, neuronios, sinapses, bindings);
    if (ram_mb >= (double)brain->limits.max_ram_mb) {
        if (motivo != NULL && motivo_tamanho > 0) {
            snprintf(motivo, motivo_tamanho,
                     "limite de RAM estimado atingido (%.1f MB de %u MB)",
                     ram_mb, brain->limits.max_ram_mb);
        }
        return 0;
    }
    return 1;
}

int auto_limites_crescimento_ok(const Brain *brain,
                                unsigned int novos_neuronios,
                                unsigned int novas_sinapses,
                                unsigned int novos_bindings,
                                char *motivo, size_t motivo_tamanho)
{
    Brain *mutavel = (Brain *)brain;
    int ok = 0;

    if (brain == NULL) {
        return auto_limites_crescimento_ok_locked(
            NULL, novos_neuronios, novas_sinapses, novos_bindings,
            motivo, motivo_tamanho);
    }
    pthread_mutex_lock(&mutavel->lock);
    ok = auto_limites_crescimento_ok_locked(
        brain, novos_neuronios, novas_sinapses, novos_bindings,
        motivo, motivo_tamanho);
    pthread_mutex_unlock(&mutavel->lock);
    return ok;
}

int auto_limites_ok(const Brain *brain, char *motivo, size_t motivo_tamanho)
{
    return auto_limites_crescimento_ok(brain, 0, 0, 0, motivo,
                                       motivo_tamanho);
}

/* ---------- Leitura frase por frase ---------- */

/* Foto das contagens antes de aprender, para medir o que foi novo.
 * Lacunas resolvidas nao entram aqui: sao contadas diretamente
 * durante a leitura (uma so fonte de contagem). */
typedef struct {
    unsigned int palavras;
    unsigned int fatos;
    unsigned int episodios;
    unsigned int associacoes;
} FotoContagens;

static void tirar_foto(const Brain *brain, FotoContagens *foto)
{
    foto->palavras = lexicon_count(brain->lexicon);
    foto->fatos = semmem_count(brain->semmem);
    foto->episodios = episodic_count(brain->episodic);
    foto->associacoes = assoc_count(brain->assoc);
}

static void somar_delta(AutoLearnStats *stats, const Brain *brain,
                        const FotoContagens *antes)
{
    unsigned int agora = 0;

    agora = lexicon_count(brain->lexicon);
    if (agora > antes->palavras) {
        stats->palavras_novas += agora - antes->palavras;
    }
    agora = semmem_count(brain->semmem);
    if (agora > antes->fatos) {
        stats->fatos_novos += agora - antes->fatos;
    }
    agora = episodic_count(brain->episodic);
    if (agora > antes->episodios) {
        stats->episodios_novos += agora - antes->episodios;
    }
    agora = assoc_count(brain->assoc);
    if (agora > antes->associacoes) {
        stats->associacoes_novas += agora - antes->associacoes;
    }
}

/* Estado do leitor de frases: acumula caracteres ate o terminador e
 * entrega cada frase valida ao callback cb (1 = continua, 0 = para).
 * stats e opcional (NULL na iteracao generica). */
typedef struct {
    Brain *brain;
    AutoLearnStats *stats;
    AutoFraseCb cb;
    void *cb_ctx;
    char frase[FRASE_TAMANHO_MAX];
    size_t n;
    unsigned int validas; /* frases validas ja entregues ao callback */
    int parou;
} LeitorFrases;

/* 1 se a frase vale a pena aprender: ao menos 4 bytes, ao menos uma
 * letra e ao menos 2 palavras. Ignora linhas vazias e lixo (so
 * pontuacao, so numeros, palavra solta). */
int auto_frase_valida(const char *s)
{
    size_t len = strlen(s);
    size_t i = 0;
    int letras = 0;
    int palavras = 0;
    int em_palavra = 0;

    if (len < 4) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];

        if (eh_letra(c)) {
            letras++;
            if (!em_palavra) {
                palavras++;
                em_palavra = 1;
            }
        } else {
            em_palavra = 0;
        }
    }
    return letras > 0 && palavras >= 2;
}

/* Tira os espacos e a pontuacao final das pontas da frase. */
static void aparar_frase(char *s)
{
    size_t inicio = 0;
    size_t fim = 0;
    size_t n = 0;

    while (s[inicio] == ' ' || s[inicio] == '\t' || s[inicio] == '\r') {
        inicio++;
    }
    fim = strlen(s);
    while (fim > inicio && (s[fim - 1] == ' ' || s[fim - 1] == '\t' ||
                            s[fim - 1] == '\r' || s[fim - 1] == ',' ||
                            s[fim - 1] == ';' || s[fim - 1] == ':')) {
        fim--;
    }
    n = fim - inicio;
    if (inicio > 0) {
        memmove(s, s + inicio, n);
    }
    s[n] = '\0';
}

/* Associa os conceitos de conteudo da frase (palavras que aparecem
 * juntas na mesma frase, em pares vizinhos). Conta quantas sao novas e
 * quantas foram reforcadas (parametros NULL sao ignorados). */
static void associar_conceitos(Brain *brain, char tokens[][64], int ntok,
                               unsigned int *novas,
                               unsigned int *reforcadas)
{
    unsigned long ids[8];
    int n = 0;
    int i = 0;

    for (i = 0; i < ntok && n < 8; i++) {
        WordEntry *entrada = NULL;

        if (!auto_eh_palavra_conteudo(tokens[i])) {
            continue;
        }
        entrada = lexicon_find(brain->lexicon, tokens[i]);
        if (entrada != NULL) {
            ids[n++] = entrada->id;
        }
    }
    for (i = 0; i + 1 < n; i++) {
        if (assoc_strength(brain->assoc, ids[i], ids[i + 1]) > 0.0f) {
            if (reforcadas != NULL) {
                (*reforcadas)++;
            }
        } else {
            if (novas != NULL) {
                (*novas)++;
            }
        }
        assoc_add(brain->assoc, ids[i], ids[i + 1], 0.3f);
    }
}

/* Associa os conceitos de conteudo de uma frase (palavras vizinhas). */
void auto_associar_frase(Brain *brain, const char *frase)
{
    auto_associar_frase_contando(brain, frase, NULL, NULL);
}

/* Como auto_associar_frase, mas conta novas e reforcadas. */
void auto_associar_frase_contando(Brain *brain, const char *frase,
                                  unsigned int *novas,
                                  unsigned int *reforcadas)
{
    char tokens[32][64];
    int ntok = 0;

    if (brain == NULL || frase == NULL) {
        return;
    }
    pthread_mutex_lock(&brain->lock);
    ntok = auto_tokenizar(frase, tokens, 32);
    associar_conceitos(brain, tokens, ntok, novas, reforcadas);
    pthread_mutex_unlock(&brain->lock);
}

/* Contexto do callback de aprendizado (/ler): cerebro + estatisticas. */
typedef struct {
    Brain *brain;
    AutoLearnStats *stats;
    int somente_lacunas; /* 1: so verifica lacunas, sem aprender */
} AprenderCtx;

/* Callback de aprendizado: aprende de uma frase ja separada e validada.
 * Devolve 1 para continuar ou 0 para parar (limite de seguranca). */
static int aprender_frase_cb(const char *frase, void *ctx)
{
    AprenderCtx *ap = (AprenderCtx *)ctx;
    Brain *brain = ap->brain;
    AutoLearnStats *stats = ap->stats;
    AutoFato fatos[2];
    int n_fatos = 0;

    n_fatos = auto_extrair_fatos(frase, fatos, 2);
    if (ap->somente_lacunas) {
        if (!auto_frase_contem_negacao(frase) &&
            strchr(frase, '?') == NULL) {
            int resolvidas = auto_check_gaps_for_facts(brain, fatos,
                                                        n_fatos);
            if (resolvidas > 0) {
                stats->lacunas_resolvidas += (unsigned int)resolvidas;
            }
        }
        return 1;
    }
    /* Limite de seguranca: para de aprender (nao aprende esta frase
     * nem as proximas) e guarda o motivo. */
    if (!auto_limites_ok(brain, stats->motivo_limite,
                         sizeof stats->motivo_limite)) {
        stats->parou_por_limite = 1;
        return 0;
    }
    /* (a) palavras novas no lexico, episodios e fatos semanticos
     * reconhecidos pelo aprendizado central. */
    brain_learn_text(brain, frase, 1);
    /* (b) curiosidade: cada fato extraido pode responder uma lacuna. */
    if (!auto_frase_contem_negacao(frase) && strchr(frase, '?') == NULL) {
        int resolvidas = auto_check_gaps_for_facts(brain, fatos, n_fatos);
        if (resolvidas > 0) {
            stats->lacunas_resolvidas += (unsigned int)resolvidas;
        }
    }
    /* (d) associacoes entre os conceitos da frase. */
    auto_associar_frase(brain, frase);
    stats->frases_validas++;
    /* Leitura em lotes: a cada lote o cerebro faz um tick
     * (consolidacao/esquecimento), sem travar o chat. */
    if (stats->frases_validas % AUTO_LOTE_FRASES == 0) {
        brain_tick(brain);
    }
    return 1;
}

/* Descarrega a frase acumulada (se houver) e recomeca. */
static void descarregar_frase(LeitorFrases *leitor)
{
    if (leitor->n == 0) {
        return;
    }
    leitor->frase[leitor->n] = '\0';
    aparar_frase(leitor->frase);
    if (leitor->frase[0] != '\0') {
        if (leitor->stats != NULL) {
            leitor->stats->frases_lidas++;
        }
        if (auto_frase_valida(leitor->frase)) {
            leitor->validas++;
            if (leitor->cb != NULL &&
                !leitor->cb(leitor->frase, leitor->cb_ctx)) {
                leitor->parou = 1;
            }
        }
    }
    leitor->n = 0;
}

/* Alimenta o leitor com um bloco de texto (qualquer tamanho). */
static void alimentar_leitor(LeitorFrases *leitor, const char *texto,
                             size_t tamanho)
{
    size_t i = 0;

    for (i = 0; i < tamanho; i++) {
        char c = texto[i];

        if (c == '.' || c == '!' || c == '?' || c == ';' || c == '\n') {
            /* Não descarte a marca interrogativa: sem ela, "X é uma cidade?"
             * chegaria ao extrator como declaração. Em frase no limite do
             * buffer, substitua o último byte para continuar fail-closed. */
            if (c == '?' && leitor->n > 0) {
                if (leitor->n + 1 < sizeof leitor->frase) {
                    leitor->frase[leitor->n++] = c;
                } else {
                    leitor->frase[leitor->n - 1] = c;
                }
            }
            descarregar_frase(leitor);
        } else if (leitor->n + 1 < sizeof leitor->frase) {
            leitor->frase[leitor->n++] = c;
        }
        /* Se a frase estourou o buffer, descarta o resto ate o
         * terminador (frase truncada, sem travar a leitura). */
        if (leitor->parou) {
            return;
        }
    }
}

/* ---------- API publica ---------- */

void auto_stats_init(AutoLearnStats *stats)
{
    if (stats == NULL) {
        return;
    }
    memset(stats, 0, sizeof *stats);
}

unsigned int auto_percorrer_frases_texto(const char *texto, AutoFraseCb cb,
                                         void *ctx)
{
    LeitorFrases leitor;

    if (texto == NULL || cb == NULL) {
        return 0;
    }
    memset(&leitor, 0, sizeof leitor);
    leitor.cb = cb;
    leitor.cb_ctx = ctx;
    alimentar_leitor(&leitor, texto, strlen(texto));
    descarregar_frase(&leitor);
    return leitor.validas;
}

unsigned int auto_percorrer_frases_arquivo(const char *caminho,
                                           AutoFraseCb cb, void *ctx)
{
    LeitorFrases leitor;
    FILE *f = NULL;
    char bloco[BLOCO_LEITURA];
    size_t lidos = 0;

    if (caminho == NULL || cb == NULL) {
        return 0;
    }
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0;
    }
    memset(&leitor, 0, sizeof leitor);
    leitor.cb = cb;
    leitor.cb_ctx = ctx;
    while ((lidos = fread(bloco, 1, sizeof bloco, f)) > 0) {
        alimentar_leitor(&leitor, bloco, lidos);
        if (leitor.parou) {
            break;
        }
    }
    descarregar_frase(&leitor);
    fclose(f);
    return leitor.validas;
}

int auto_learn_text(Brain *brain, const char *texto, AutoLearnStats *stats)
{
    AutoLearnStats local;
    FotoContagens antes;
    LeitorFrases leitor;
    AprenderCtx ap;

    if (brain == NULL || texto == NULL) {
        return 0;
    }
    if (stats == NULL) {
        auto_stats_init(&local);
        stats = &local;
    }
    tirar_foto(brain, &antes);
    memset(&leitor, 0, sizeof leitor);
    ap.brain = brain;
    ap.stats = stats;
    ap.somente_lacunas = 0;
    leitor.brain = brain;
    leitor.stats = stats;
    leitor.cb = aprender_frase_cb;
    leitor.cb_ctx = &ap;
    alimentar_leitor(&leitor, texto, strlen(texto));
    descarregar_frase(&leitor);
    somar_delta(stats, brain, &antes);
    return 1;
}

int auto_learn_file(Brain *brain, const char *caminho,
                    AutoLearnStats *stats)
{
    AutoLearnStats local;
    FotoContagens antes;
    LeitorFrases leitor;
    AprenderCtx ap;
    FILE *f = NULL;
    char bloco[BLOCO_LEITURA];
    size_t lidos = 0;

    if (brain == NULL || caminho == NULL) {
        return 0;
    }
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0;
    }
    if (stats == NULL) {
        auto_stats_init(&local);
        stats = &local;
    }
    tirar_foto(brain, &antes);
    memset(&leitor, 0, sizeof leitor);
    ap.brain = brain;
    ap.stats = stats;
    ap.somente_lacunas = 0;
    leitor.brain = brain;
    leitor.stats = stats;
    leitor.cb = aprender_frase_cb;
    leitor.cb_ctx = &ap;
    while ((lidos = fread(bloco, 1, sizeof bloco, f)) > 0) {
        alimentar_leitor(&leitor, bloco, lidos);
        if (leitor.parou) {
            break;
        }
    }
    descarregar_frase(&leitor);
    fclose(f);
    somar_delta(stats, brain, &antes);
    return 1;
}

int auto_register_gap(Brain *brain, const char *pergunta)
{
    if (brain == NULL) {
        return 0;
    }
    return gaps_register(brain->gaps, pergunta, brain->intentions);
}

int auto_check_gaps_for_text(Brain *brain, const char *texto)
{
    AutoLearnStats stats;
    AprenderCtx ap;
    LeitorFrases leitor;

    if (brain == NULL || texto == NULL) {
        return 0;
    }
    auto_stats_init(&stats);
    ap.brain = brain;
    ap.stats = &stats;
    ap.somente_lacunas = 1;
    memset(&leitor, 0, sizeof leitor);
    leitor.brain = brain;
    leitor.stats = &stats;
    leitor.cb = aprender_frase_cb;
    leitor.cb_ctx = &ap;
    alimentar_leitor(&leitor, texto, strlen(texto));
    descarregar_frase(&leitor);
    return (int)stats.lacunas_resolvidas;
}

int auto_eh_pergunta(const char *texto)
{
    return gaps_looks_like_question(texto);
}

unsigned int auto_gaps_abertas(const Brain *brain)
{
    if (brain == NULL) {
        return 0;
    }
    return gaps_count_open(brain->gaps);
}

void auto_listar_lacunas(const Brain *brain)
{
    unsigned int i = 0;
    unsigned int abertas = 0;

    if (brain == NULL) {
        return;
    }
    for (i = 0; i < gaps_count(brain->gaps); i++) {
        const KnowledgeGap *lacuna = gaps_get(brain->gaps, i);

        if (lacuna == NULL || lacuna->resolved) {
            continue;
        }
        abertas++;
        printf("  [%u] \"%s\" (perguntada %u vez%s)\n", abertas,
               lacuna->question, lacuna->times_asked,
               lacuna->times_asked == 1 ? "" : "es");
    }
    if (abertas == 0) {
        printf("  Nenhuma lacuna aberta. O cérebro sabe responder "
               "tudo o que foi perguntado.\n");
    } else {
        printf("  %u lacuna%s aberta%s. Leia um texto com a resposta "
               "(/ler) para resolver.\n",
               abertas, abertas == 1 ? "" : "s",
               abertas == 1 ? "" : "s");
    }
    fflush(stdout);
}

/* ---------- Modo --auto: pasta de .txt ---------- */

/* 1 se o nome termina em ".txt" (sem diferenciar maiusculas). */
static int eh_txt(const char *nome)
{
    size_t tam = strlen(nome);

    if (tam < 4) {
        return 0;
    }
    return tolower((unsigned char)nome[tam - 4]) == '.' &&
           tolower((unsigned char)nome[tam - 3]) == 't' &&
           tolower((unsigned char)nome[tam - 2]) == 'x' &&
           tolower((unsigned char)nome[tam - 1]) == 't';
}

static int comparar_nomes(const void *a, const void *b)
{
    const char * const *na = (const char * const *)a;
    const char * const *nb = (const char * const *)b;

    return strcmp(*na, *nb);
}

/* Duplica uma string (strdup nao e C11 estrito; aqui e manual para
 * compilar sem warnings com -std=c11 tambem no Termux). */
static char *duplicar_texto(const char *s)
{
    size_t tam = strlen(s) + 1;
    char *copia = malloc(tam);

    if (copia == NULL) {
        return NULL;
    }
    memcpy(copia, s, tam);
    return copia;
}

int auto_learn_folder(Brain *brain, const char *pasta,
                      const char *dir_checkpoint, AutoLearnStats *stats)
{
    AutoLearnStats local;
    AutoLearnStats por_arquivo;
    DIR *dir = NULL;
    struct dirent *entrada = NULL;
    char *nomes[AUTO_MAX_ARQUIVOS];
    unsigned int n_arquivos = 0;
    unsigned int i = 0;
    char dir_ck[1024];

    if (brain == NULL || pasta == NULL) {
        return 0;
    }
    if (stats == NULL) {
        auto_stats_init(&local);
        stats = &local;
    }
    dir = opendir(pasta);
    if (dir == NULL) {
        printf("[auto] Não consegui abrir a pasta \"%s\".\n", pasta);
        fflush(stdout);
        return 0;
    }
    while ((entrada = readdir(dir)) != NULL &&
           n_arquivos < AUTO_MAX_ARQUIVOS) {
        char caminho[1024];
        struct stat st;

        if (!eh_txt(entrada->d_name)) {
            continue;
        }
        if (snprintf(caminho, sizeof caminho, "%s/%s", pasta,
                     entrada->d_name) >= (int)sizeof caminho) {
            continue;
        }
        if (stat(caminho, &st) != 0 || !S_ISREG(st.st_mode)) {
            continue;
        }
        nomes[n_arquivos] = duplicar_texto(entrada->d_name);
        if (nomes[n_arquivos] == NULL) {
            break;
        }
        n_arquivos++;
    }
    closedir(dir);
    if (n_arquivos == 0) {
        printf("[auto] Nenhum arquivo .txt encontrado em \"%s\".\n",
               pasta);
        fflush(stdout);
        return 1;
    }
    qsort(nomes, n_arquivos, sizeof nomes[0], comparar_nomes);
    printf("[auto] %u arquivo%s .txt em \"%s\". Aprendendo...\n",
           n_arquivos, n_arquivos == 1 ? "" : "s", pasta);
    fflush(stdout);
    for (i = 0; i < n_arquivos; i++) {
        char caminho[1024];

        auto_stats_init(&por_arquivo);
        if (snprintf(caminho, sizeof caminho, "%s/%s", pasta,
                     nomes[i]) >= (int)sizeof caminho) {
            printf("[auto] (%u/%u) %s: caminho longo demais, pulado.\n",
                   i + 1, n_arquivos, nomes[i]);
            fflush(stdout);
            free(nomes[i]);
            continue;
        }
        if (!auto_learn_file(brain, caminho, &por_arquivo)) {
            printf("[auto] (%u/%u) %s: não consegui ler.\n", i + 1,
                   n_arquivos, nomes[i]);
            fflush(stdout);
            free(nomes[i]);
            continue;
        }
        stats->arquivos_lidos++;
        stats->frases_lidas += por_arquivo.frases_lidas;
        stats->frases_validas += por_arquivo.frases_validas;
        stats->palavras_novas += por_arquivo.palavras_novas;
        stats->fatos_novos += por_arquivo.fatos_novos;
        stats->episodios_novos += por_arquivo.episodios_novos;
        stats->associacoes_novas += por_arquivo.associacoes_novas;
        stats->lacunas_resolvidas += por_arquivo.lacunas_resolvidas;
        if (por_arquivo.parou_por_limite) {
            stats->parou_por_limite = 1;
            snprintf(stats->motivo_limite, sizeof stats->motivo_limite,
                     "%s", por_arquivo.motivo_limite);
        }
        printf("[auto] (%u/%u) %s: %u frases, %u palavras novas, "
               "%u fatos novos, %u lacunas resolvidas.\n",
               i + 1, n_arquivos, nomes[i], por_arquivo.frases_validas,
               por_arquivo.palavras_novas, por_arquivo.fatos_novos,
               por_arquivo.lacunas_resolvidas);
        fflush(stdout);
        free(nomes[i]);
        if (stats->parou_por_limite) {
            printf("[auto] Parei por limite de segurança: %s\n",
                   stats->motivo_limite);
            fflush(stdout);
            break;
        }
    }
    if (dir_checkpoint != NULL && dir_checkpoint[0] != '\0') {
        snprintf(dir_ck, sizeof dir_ck, "%s", dir_checkpoint);
    } else {
        snprintf(dir_ck, sizeof dir_ck, "%s/checkpoint", pasta);
    }
    printf("[auto] Total: %u arquivos, %u frases, %u palavras novas, "
           "%u fatos novos, %u episódios, %u associações, "
           "%u lacunas resolvidas.\n",
           stats->arquivos_lidos, stats->frases_validas,
           stats->palavras_novas, stats->fatos_novos,
           stats->episodios_novos, stats->associacoes_novas,
           stats->lacunas_resolvidas);
    printf("[auto] Salvando checkpoint em \"%s\"...\n", dir_ck);
    fflush(stdout);
    if (!brain_save(brain, dir_ck)) {
        printf("[auto] Falha ao salvar o checkpoint em \"%s\".\n",
               dir_ck);
        fflush(stdout);
        return 0;
    }
    printf("[auto] Checkpoint salvo em \"%s\".\n", dir_ck);
    fflush(stdout);
    return 1;
}
