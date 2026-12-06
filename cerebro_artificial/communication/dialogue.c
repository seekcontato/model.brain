/* dialogue.c - Dialogo: o ciclo completo de uma conversa (Etapa 10).
 * ENTRADA -> metabolismo (conversacao) -> memoria -> pensamento
 * interno -> pensamento verbal -> autocorrecao -> RESPOSTA, com
 * aprendizado em segundo plano e volta ao repouso.
 * O cerebro tem a personalidade de um assistente formal, como JARVIS:
 * trata o usuario por "Senhor" nas respostas geradas aqui.
 *
 * Como ele responde (versao autorregressiva, 1.2.0):
 * 1. Saudacao pura ("oi", "ola", "bom dia"...) recebe uma saudacao
 *    de volta, nao "nao sei".
 * 2. Pergunta de identidade ("quem e voce?", "quem te criou?") e
 *    respondida com o conhecimento embutido: ele e o Cerebro Neural,
 *    criado pelo Sergio.
 * 3. Qualquer outra entrada e respondida pelo PREDITOR
 *    AUTORREGRESSIVO: ele gera a resposta palavra por palavra com
 *    as palavras da pergunta como contexto (trigrama com backoff
 *    para bigrama). A melhor lembranca GUIA a geracao — as palavras
 *    dela viram sementes extras — em vez de entregar a resposta
 *    pronta. Se a geracao nao conseguir compor nada, a melhor
 *    lembranca vira a resposta (limiar 2.0, como antes). So entao,
 *    sem lembranca e sem geracao, ele admite que nao sabe e
 *    registra a lacuna.
 * A entrada passa antes por expansao de abreviacoes ("vc" vira
 * "você") e a comparacao casa palavras pelo radical ("funcionar"
 * casa com "funciona"), sem mudar as palavras exibidas.
 * A busca e feita em uma unica passada sobre fatos e episodios, nao
 * uma varredura por palavra da pergunta.
 * Em pt-BR. */
#include "communication/dialogue.h"

#include "core/brain.h"
#include "cognition/internal_thought.h"
#include "cognition/self_correction.h"
#include "cognition/verbal_thought.h"
#include "language/geracao.h"
#include "language/morphology.h"
#include "language/semantic_network.h"
#include "storage/checkpoint.h"
#include "learning/autonomous_learning.h"
#include "learning/continuous_learning.h"
#include "learning/experience.h"
#include "memory/episodic_memory.h"
#include "memory/semantic_memory.h"
#include "metabolism/cognitive_metabolism.h"

#include <stdio.h>
#include <string.h>

#define RESPOSTA_TAMANHO 1024
#define ENTRADA_DOBRADA_TAMANHO 1024
#define MAX_PALAVRAS_PERGUNTA 32
/* Pontuacao minima para uma lembranca virar resposta. Um fato com 1
 * palavra em comum e confianca 0,9 vale 2,9; um episodio com 2
 * palavras em comum vale 2,0 ou mais. Abaixo disso, "nao sei". */
#define LIMIAR_RESPOSTA 2.0f

/* 1 se o byte faz parte de uma palavra (letra ASCII, digito ou byte
 * acentuado UTF-8, que tem o bit alto ligado). */
static int eh_letra_palavra(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c >= 0x80;
}

/* Dobra acentos e minusculas: "Você" vira "voce", "França" vira
 * "franca", "NÃO" vira "nao". So letras latinas comuns (o alfabeto
 * do projeto); outros bytes passam intactos. */
static void dobrar_acentos(char *dst, size_t dst_size, const char *src)
{
    size_t i = 0;
    size_t n = 0;

    if (dst_size == 0) {
        return;
    }
    while (src[i] != '\0' && n + 1 < dst_size) {
        unsigned char c = (unsigned char)src[i];

        if (c >= 'A' && c <= 'Z') {
            dst[n++] = (char)(c - 'A' + 'a');
            i++;
        } else if (c == 0xC3 && src[i + 1] != '\0') {
            unsigned char d = (unsigned char)src[i + 1];
            char base = 0;

            if (d >= 0x80 && d <= 0x85) {
                base = 'a'; /* À Á Â Ã Ä Å */
            } else if (d == 0x87) {
                base = 'c'; /* Ç */
            } else if (d >= 0x88 && d <= 0x8B) {
                base = 'e'; /* È É Ê Ë */
            } else if (d >= 0x8C && d <= 0x8F) {
                base = 'i'; /* Ì Í Î Ï */
            } else if (d >= 0x92 && d <= 0x96) {
                base = 'o'; /* Ò Ó Ô Õ Ö */
            } else if (d >= 0x99 && d <= 0x9A) {
                base = 'u'; /* Ù Ú */
            } else if (d == 0x9C) {
                base = 'u'; /* Ü */
            } else if (d >= 0xA0 && d <= 0xA5) {
                base = 'a'; /* à á â ã ä å */
            } else if (d == 0xA7) {
                base = 'c'; /* ç */
            } else if (d >= 0xA8 && d <= 0xAB) {
                base = 'e'; /* è é ê ë */
            } else if (d >= 0xAC && d <= 0xAF) {
                base = 'i'; /* ì í î ï */
            } else if (d >= 0xB2 && d <= 0xB6) {
                base = 'o'; /* ò ó ô õ ö */
            } else if (d >= 0xB9 && d <= 0xBA) {
                base = 'u'; /* ù ú */
            } else if (d == 0xBC) {
                base = 'u'; /* ü */
            }
            if (base != 0) {
                dst[n++] = base;
                i += 2;
            } else {
                dst[n++] = (char)c;
                i++;
            }
        } else {
            dst[n++] = (char)c;
            i++;
        }
    }
    dst[n] = '\0';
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

/* Palavras que nao dizem nada sozinhas na hora de ranquear (artigos,
 * preposicoes, pronomes, verbos genericos e o enchimento dos textos
 * de exemplo: "com o passar do tempo, ... influencia a maneira como
 * entendemos o mundo"). Sem elas, "faca" nao casa com "faca pausas"
 * e "tempo" nao casa com "com o passar do tempo". */
static int eh_stopword(const char *palavra)
{
    static const char *lista[] = {
        "o", "a", "os", "as", "de", "do", "da", "dos", "das", "em",
        "no", "na", "nos", "nas", "por", "pelo", "pela", "pelos",
        "pelas", "com", "que", "se", "e", "ou", "mas", "ao", "aos",
        "me", "te", "lhe", "seu", "sua", "seus", "suas", "meu",
        "minha", "meus", "minhas", "teu", "tua", "teus", "tuas",
        "nosso", "nossa", "dele", "dela", "deles", "delas", "isto",
        "isso", "esse", "essa", "este", "esta", "aquele", "aquela",
        "aquilo", "quem", "qual", "quais", "onde", "quando", "como",
        "quanto", "quantos", "quantas", "porque", "pois", "ja", "nao",
        "sim", "eu", "voce", "vc", "tu", "ele", "ela", "eles", "elas",
        "um", "uma", "uns", "umas", "num", "numa", "nuns", "numas",
        "nossos", "nossas", "vosso", "vossa", "vossos", "vossas",
        "desse", "dessa", "deste", "desta", "daquele", "daquela",
        "nesse", "nessa", "neste", "nesta", "naquele", "naquela",
        "nem", "porem", "the", "of", "to", "in", "on", "and", "for",
        "with", "from",
        "ser", "sao", "eh", "foi", "foram", "sou", "estou", "esta",
        "estao", "estava", "era", "eram", "tem", "tinha", "vai", "vou",
        "pode", "podem", "poder", "fazer", "faca", "faz", "fez",
        "dizer", "disse", "saber", "sei", "querer", "quer", "ver",
        "viu", "dar", "deu", "ficar", "fica", "ficou", "haver", "ha",
        "ir", "vir", "ter", "estar", "cria", "criou", "sobre", "tipo",
        "entre", "ate", "la", "ca", "ai", "entao", "tambem", "so",
        "ainda", "agora", "hoje", "ontem", "depois", "antes", "cada",
        "todo", "toda", "todos", "todas", "outro", "outra", "mesmo",
        "mesma", "nada", "ninguem", "alguem", "algo", "tanto",
        "tempo", "maneira", "mundo", "influencia", "explicacao",
        "explicacoes", "limite", "limites", "varias", "varios",
        "coisa", "coisas", "pessoa", "pessoas", "gente", "vez",
        "vezes", NULL
    };
    int i = 0;

    for (i = 0; lista[i] != NULL; i++) {
        if (strcmp(palavra, lista[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* 1 se a palavra tem conteudo para o ranqueamento: 3+ letras e nao
 * e stopword. */
static int eh_palavra_conteudo(const char *palavra)
{
    return strlen(palavra) >= 3 && !eh_stopword(palavra);
}

/* 1 se as palavras casam: iguais, com o mesmo radical ("funcionar"
 * casa com "funciona", "gatos" com "gato", "dormem" com "dorme"),
 * ou com radical comum de 4+ letras e ambas com 5+ letras (ex.:
 * processando/processador, gosta/gosto, cidade/cidades). */
static int palavras_casam(const char *a, const char *b)
{
    size_t la = strlen(a);
    size_t lb = strlen(b);
    size_t i = 0;

    if (la == 0 || lb == 0) {
        return 0;
    }
    if (strcmp(a, b) == 0) {
        return 1;
    }
    if (morph_mesmo_radical(a, b)) {
        return 1;
    }
    if (la < 5 || lb < 5) {
        return 0;
    }
    while (a[i] != '\0' && b[i] != '\0' && a[i] == b[i]) {
        i++;
    }
    return i >= 4;
}

/* Quantas palavras de conteudo da pergunta casam com alguma palavra
 * da lista do candidato. Cada palavra da pergunta conta uma vez. */
static int contar_sobreposicao(char palavras[][64], int n_palavras,
                               char candidato[][64], int n_candidato)
{
    int total = 0;
    int i = 0;
    int j = 0;

    for (i = 0; i < n_palavras; i++) {
        for (j = 0; j < n_candidato; j++) {
            if (palavras_casam(palavras[i], candidato[j])) {
                total++;
                break;
            }
        }
    }
    return total;
}

/* 1 se a palavra inteira aparece no texto (com espacos ao redor, para
 * nao casar "quem" dentro de outra palavra). O texto ja vem dobrado
 * e com um espaco no inicio e no fim. */
static int contem_palavra(const char *texto_com_espacos, const char *palavra)
{
    char busca[72];

    snprintf(busca, sizeof busca, " %s ", palavra);
    return strstr(texto_com_espacos, busca) != NULL;
}

/* Saudacao pura ("oi", "ola", "bom dia"...): a entrada inteira, sem
 * pontuacao, e uma saudacao. Escreve a resposta e devolve 1. */
static int responder_saudacao(const char *dobrada, char *out,
                              size_t out_size)
{
    char limpa[128];
    size_t inicio = 0;
    size_t fim = 0;
    size_t n = 0;
    size_t i = 0;

    while (dobrada[inicio] == ' ' || dobrada[inicio] == '.' ||
           dobrada[inicio] == '!' || dobrada[inicio] == '?' ||
           dobrada[inicio] == ',') {
        inicio++;
    }
    fim = strlen(dobrada);
    while (fim > inicio && (dobrada[fim - 1] == ' ' ||
                            dobrada[fim - 1] == '.' ||
                            dobrada[fim - 1] == '!' ||
                            dobrada[fim - 1] == '?' ||
                            dobrada[fim - 1] == ',')) {
        fim--;
    }
    if (fim - inicio >= sizeof limpa) {
        return 0;
    }
    for (i = inicio; i < fim; i++) {
        limpa[n++] = dobrada[i];
    }
    limpa[n] = '\0';
    if (strcmp(limpa, "oi") == 0 || strcmp(limpa, "ola") == 0 ||
        strcmp(limpa, "eai") == 0 || strcmp(limpa, "eae") == 0 ||
        strcmp(limpa, "hey") == 0 || strcmp(limpa, "hello") == 0 ||
        strcmp(limpa, "opa") == 0) {
        snprintf(out, out_size, "Olá, Senhor.");
        return 1;
    }
    if (strcmp(limpa, "bom dia") == 0) {
        snprintf(out, out_size, "Bom dia, Senhor.");
        return 1;
    }
    if (strcmp(limpa, "boa tarde") == 0) {
        snprintf(out, out_size, "Boa tarde, Senhor.");
        return 1;
    }
    if (strcmp(limpa, "boa noite") == 0) {
        snprintf(out, out_size, "Boa noite, Senhor.");
        return 1;
    }
    return 0;
}

/* Identidade: o cerebro sabe quem e e quem o criou (conhecimento
 * embutido, nao depende de treino). Escreve a resposta e devolve 1. */
static int responder_identidade(const char *dobrada, char *out,
                                size_t out_size)
{
    char limpa[ENTRADA_DOBRADA_TAMANHO];
    char com_espacos[ENTRADA_DOBRADA_TAMANHO + 2];
    int tem_quem = 0;
    int tem_voce = 0;
    int tem_criou = 0;
    int tem_nome = 0;
    int tem_oque = 0;
    size_t i = 0;

    /* Pontuacao vira espaco, para "voce?" casar com "voce". */
    for (i = 0; dobrada[i] != '\0' && i + 1 < sizeof limpa; i++) {
        char c = dobrada[i];

        limpa[i] = eh_letra_palavra((unsigned char)c) || c == ' ' ? c : ' ';
    }
    limpa[i] = '\0';
    snprintf(com_espacos, sizeof com_espacos, " %s ", limpa);
    tem_quem = contem_palavra(com_espacos, "quem");
    tem_voce = contem_palavra(com_espacos, "voce") ||
               contem_palavra(com_espacos, "vc") ||
               contem_palavra(com_espacos, "tu");
    tem_criou = contem_palavra(com_espacos, "criou") ||
                contem_palavra(com_espacos, "fez") ||
                contem_palavra(com_espacos, "desenvolveu");
    tem_nome = contem_palavra(com_espacos, "nome");
    tem_oque = strstr(com_espacos, " o que ") != NULL;
    /* Criador antes de identidade: "quem criou voce?" e do criador. */
    if (tem_quem && tem_criou) {
        snprintf(out, out_size, "Fui criado pelo Sergio, Senhor.");
        return 1;
    }
    if (tem_quem && tem_voce) {
        snprintf(out, out_size, "Eu sou o Cérebro Neural, Senhor.");
        return 1;
    }
    if (tem_nome && (contem_palavra(com_espacos, "seu") ||
                     contem_palavra(com_espacos, "qual") ||
                     contem_palavra(com_espacos, "teu"))) {
        snprintf(out, out_size, "Meu nome é Cérebro Neural, Senhor.");
        return 1;
    }
    if (tem_oque && tem_voce) {
        snprintf(out, out_size, "Eu sou o Cérebro Neural, Senhor.");
        return 1;
    }
    return 0;
}

/* Uma candidata a resposta: a melhor lembranca, com sua pontuacao. */
typedef struct {
    float score;
    unsigned long tick; /* desempate: a mais recente vence */
    char texto[512];    /* frase da resposta, ja formatada */
} Candidato;

/* Coloca a string em minusculas (ASCII + maiusculas acentuadas
 * latin-1 em UTF-8). As respostas de memoria seguem o estilo
 * antigo do cerebro ("capital e paris"), em minusculas. */
static void minusculas(char *s)
{
    size_t i = 0;
    while (s[i] != '\0') {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'A' && c <= 'Z') {
            s[i] = (char)(c + ('a' - 'A'));
            i++;
        } else if (c == 0xC3 && s[i + 1] != '\0') {
            unsigned char d = (unsigned char)s[i + 1];
            if (d >= 0x80 && d <= 0x9E && d != 0x97) {
                s[i + 1] = (char)(d + 0x20);
            }
            i += 2;
        } else {
            i++;
        }
    }
}

/* Garante ponto final na frase (sem duplicar . ! ?). */
static void garantir_ponto_final(char *texto)
{
    size_t n = strlen(texto);

    while (n > 0 && texto[n - 1] == ' ') {
        texto[--n] = '\0';
    }
    if (n == 0) {
        return;
    }
    if (texto[n - 1] != '.' && texto[n - 1] != '!' &&
        texto[n - 1] != '?') {
        if (n + 1 < 512) {
            texto[n] = '.';
            texto[n + 1] = '\0';
        }
    }
}

/* Formata um fato como frase: "capital é paris." (minusculo, como
 * fica guardado na memoria semantica). */
static void formatar_fato(char *dst, size_t dst_size, const Fact *fato)
{
    snprintf(dst, dst_size, "%.60s %s %.60s", fato->subject,
             fato->relation, fato->object);
    garantir_ponto_final(dst);
}

/* Ranqueia os fatos semanticos numa unica passada: a sobreposicao
 * conta palavras da pergunta que casam com sujeito ou objeto; a
 * relacao "de" vale menos (parte-de nao responde "o que e?"); a
 * confianca do fato soma. So entra quem tem sobreposicao >= 1. */
static void ranquear_fatos(Brain *brain, char palavras[][64],
                           int n_palavras, Candidato *melhor)
{
    unsigned int i = 0;

    for (i = 0; i < brain->semmem->count; i++) {
        const Fact *fato = &brain->semmem->facts[i];
        char juncao[160];
        char dobrada[160];
        char palavras_fato[8][64];
        int n_fato = 0;
        int sobreposicao = 0;
        float peso = 0.0f;
        float score = 0.0f;
        char texto[512];

        snprintf(juncao, sizeof juncao, "%s %s", fato->subject,
                 fato->object);
        dobrar_acentos(dobrada, sizeof dobrada, juncao);
        n_fato = extrair_palavras(dobrada, palavras_fato, 8);
        sobreposicao = contar_sobreposicao(palavras, n_palavras,
                                           palavras_fato, n_fato);
        /* Fato so responde com 1 palavra em comum quando a pergunta
         * tem uma unica palavra de conteudo ("o que e o cachorro?");
         * com 2+ palavras, 1 em comum nao basta ("qual e a capital
         * do japao?" nao pode responder "capital e paris"). */
        if (sobreposicao < 1 ||
            (sobreposicao < 2 && n_palavras > 1)) {
            continue;
        }
        peso = strcmp(fato->relation, "de") == 0 ? 0.4f : 1.0f;
        score = (2.0f * (float)sobreposicao + fato->confidence) * peso;
        if (score < LIMIAR_RESPOSTA) {
            continue;
        }
        if (melhor->score < 0.0f || score > melhor->score) {
            formatar_fato(texto, sizeof texto, fato);
            snprintf(melhor->texto, sizeof melhor->texto, "%s", texto);
            melhor->score = score;
            melhor->tick = 0;
        }
    }
}

/* Falante do episodio (depois de tirar "Aprendeu: "):
 * 1 = resposta (Assistente:/IA:), 2 = pergunta passada (Voce:/Pessoa:),
 * 0 = frase simples. Devolve o texto sem o prefixo em sem_prefixo. */
static int classificar_episodio(const char *texto, char *sem_prefixo,
                                size_t tamanho)
{
    const char *p = texto;

    if (strncmp(p, "Aprendeu: ", 10) == 0) {
        p += 10;
    }
    if (strncmp(p, "Assistente: ", 12) == 0) {
        snprintf(sem_prefixo, tamanho, "%s", p + 12);
        return 1;
    }
    if (strncmp(p, "IA: ", 4) == 0) {
        snprintf(sem_prefixo, tamanho, "%s", p + 4);
        return 1;
    }
    if (strncmp(p, "Você: ", 7) == 0) {
        snprintf(sem_prefixo, tamanho, "%s", p + 7);
        return 2;
    }
    if (strncmp(p, "Pessoa: ", 8) == 0) {
        snprintf(sem_prefixo, tamanho, "%s", p + 8);
        return 2;
    }
    snprintf(sem_prefixo, tamanho, "%s", p);
    return 0;
}

/* Pre-filtro rapido: a palavra da pergunta so pode casar com um
 * episodio se as 4 primeiras letras dela aparecem no texto dobrado
 * (palavras_casam exige igualdade ou 4 letras iniciais iguais).
 * Evita tokenizar e comparar palavras dos episodios que nao tem
 * nada a ver com a pergunta. */
static int texto_tem_prefixo(const char *texto_dobrado,
                             const char *palavra)
{
    char prefixo[5];
    size_t n = strlen(palavra);

    if (n >= 4) {
        memcpy(prefixo, palavra, 4);
        prefixo[4] = '\0';
    } else {
        snprintf(prefixo, sizeof prefixo, "%.4s", palavra);
    }
    return strstr(texto_dobrado, prefixo) != NULL;
}

static int alguma_palavra_casa(const char palavras[][64], int n_palavras,
                               const char *texto_dobrado)
{
    int i;

    for (i = 0; i < n_palavras; i++) {
        char radical[64];

        if (texto_tem_prefixo(texto_dobrado, palavras[i])) {
            return 1;
        }
        /* Radical: "funcionar" casa com o episodio que tem
         * "funciona" mesmo sem as 4 letras iniciais em comum. So
         * um pre-filtro — a comparacao de verdade (palavras_casam)
         * decide depois. */
        morph_radical(palavras[i], radical, sizeof radical);
        if (strlen(radical) >= 3 &&
            strstr(texto_dobrado, radical) != NULL) {
            return 1;
        }
    }
    return 0;
}

/* Ranqueia os episodios numa unica passada sobre a memoria (em vez
 * de uma varredura por palavra da pergunta). Logs de conversa
 * ("Usuario: ...") e perguntas passadas ("Voce:/Pessoa:") nunca
 * viram resposta: pergunta nao responde pergunta. Um episodio passa
 * com 2+ palavras em comum, ou com 1 palavra quando e uma resposta
 * curta de falante (ex.: "Tudo bem, obrigado."). */
static void ranquear_episodios(Brain *brain, char palavras[][64],
                               int n_palavras, Candidato *melhor)
{
    unsigned int i = 0;

    for (i = 0; i < brain->episodic->count; i++) {
        const Episode *ep = &brain->episodic->episodes[i];
        char sem_prefixo[256];
        char dobrada[256];
        char palavras_ep[32][64];
        char todas_ep[32][64];
        int n_todas = 0;
        int n_conteudo = 0;
        int sobreposicao = 0;
        int falante = 0;
        int j = 0;
        float score = 0.0f;
        char texto[512];

        if (strncmp(ep->text, "Usuário: ", 10) == 0) {
            continue;
        }
        falante = classificar_episodio(ep->text, sem_prefixo,
                                       sizeof sem_prefixo);
        if (falante == 2) {
            continue;
        }
        dobrar_acentos(dobrada, sizeof dobrada, sem_prefixo);
        /* Pre-filtro: sem nenhuma palavra da pergunta no texto,
         * nem tokeniza nem compara (a maioria dos episodios). */
        if (!alguma_palavra_casa(palavras, n_palavras, dobrada)) {
            continue;
        }
        n_todas = extrair_palavras(dobrada, todas_ep, 32);
        for (j = 0; j < n_todas; j++) {
            if (eh_palavra_conteudo(todas_ep[j])) {
                snprintf(palavras_ep[n_conteudo], 64, "%.63s", todas_ep[j]);
                n_conteudo++;
            }
        }
        sobreposicao = contar_sobreposicao(palavras, n_palavras,
                                           todas_ep, n_todas);
        if (sobreposicao < 2 &&
            !(sobreposicao == 1 && n_conteudo <= 8 && falante == 1)) {
            continue;
        }
        score = (float)sobreposicao + ep->importance * 0.5f +
                (falante == 1 ? 1.0f : 0.0f);
        if (score < LIMIAR_RESPOSTA) {
            continue;
        }
        if (melhor->score < 0.0f || score > melhor->score + 0.01f ||
            (score >= melhor->score - 0.01f && ep->tick > melhor->tick)) {
            snprintf(texto, sizeof texto, "%s", sem_prefixo);
            garantir_ponto_final(texto);
            minusculas(texto);
            snprintf(melhor->texto, sizeof melhor->texto, "%s", texto);
            melhor->score = score;
            melhor->tick = ep->tick;
        }
    }
}

/* Busca a melhor lembranca para a pergunta: fatos e episodios
 * ranqueados, um contra o outro. Escreve a frase da resposta em out
 * e devolve 1 se alguma passou do limiar, 0 se nao sabe. */
static int buscar_melhor_resposta(Brain *brain, const char *input,
                                  char *out, size_t out_size)
{
    char dobrada[ENTRADA_DOBRADA_TAMANHO];
    char todas[32][64];
    char palavras[MAX_PALAVRAS_PERGUNTA][64];
    int n_todas = 0;
    int n_palavras = 0;
    int i = 0;
    Candidato melhor;

    melhor.score = -1.0f;
    melhor.tick = 0;
    melhor.texto[0] = '\0';
    out[0] = '\0';
    dobrar_acentos(dobrada, sizeof dobrada, input);
    n_todas = extrair_palavras(dobrada, todas, 32);
    for (i = 0; i < n_todas && n_palavras < MAX_PALAVRAS_PERGUNTA; i++) {
        if (eh_palavra_conteudo(todas[i])) {
            snprintf(palavras[n_palavras], 64, "%.63s", todas[i]);
            n_palavras++;
        }
    }
    if (n_palavras == 0) {
        return 0;
    }
    ranquear_fatos(brain, palavras, n_palavras, &melhor);
    ranquear_episodios(brain, palavras, n_palavras, &melhor);
    if (melhor.score < 0.0f) {
        return 0;
    }
    snprintf(out, out_size, "%s", melhor.texto);
    return 1;
}

/* Processa uma entrada do usuario e escreve a resposta em out.
 * Devolve 1 se respondeu, 0 se nao soube responder. */
int dialogue_respond(Brain *brain, const char *input, char *out,
                     size_t out_size)
{
    char dobrada[ENTRADA_DOBRADA_TAMANHO];
    char entrada[ENTRADA_DOBRADA_TAMANHO];
    char contexto[RESPOSTA_TAMANHO];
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
    rascunho[0] = '\0';
    contexto[0] = '\0';

    /* Abreviacoes de internet viram a palavra completa ("vc" vira
     * "você", "tb" vira "também") antes de qualquer comparacao. O
     * registro da conversa (episodio) e a lacuna guardam a entrada
     * original, como o usuario digitou. */
    morph_expandir_abreviacoes(input, entrada, sizeof entrada);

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

    /* (2) Saudacao e identidade: conhecimento embutido, antes de
     * procurar na memoria. */
    dobrar_acentos(dobrada, sizeof dobrada, entrada);
    if (responder_saudacao(dobrada, rascunho, sizeof rascunho) ||
        responder_identidade(dobrada, rascunho, sizeof rascunho)) {
        sabia = 1;
        confianca = 0.9f;
        snprintf(contexto, sizeof contexto, "%s", rascunho);
    } else {
        /* (3) AUTORREGRESSIVO PRIMEIRO: a resposta e GERADA palavra
         * por palavra com o preditor (trigrama com backoff), usando
         * as palavras da pergunta como contexto. A melhor lembranca
         * GUIA a geracao (as palavras dela viram sementes extras),
         * em vez de entregar a resposta pronta. So se a geracao
         * nao conseguir compor nada a lembranca vira a resposta
         * (limiar 2.0, como antes); sem ela, "nao sei". A resposta
         * gerada tem confianca menor que a da memoria (0,5 contra
         * 0,8): ela compoe sequencias aprendidas, nao recupera um
         * fato. */
        int gerou = 0;
        int tem_guia = 0;
        char guia[RESPOSTA_TAMANHO];

        tem_guia = buscar_melhor_resposta(brain, entrada, guia,
                                          sizeof guia);
        /* Preditor vazio (ex.: cerebro carregado de um checkpoint,
         * que nao salva os bigramas/trigramas): reconstrói os
         * pares dos episodios antes de gerar. So aqui, nunca na
         * carga — ver checkpoint.h. */
        if (brain->autoreg != NULL &&
            autoreg_pair_count(brain->autoreg) == 0) {
            checkpoint_reconstruir_bigramas(brain);
        }
        gerou = geracao_responder_guiada(brain->autoreg, entrada,
                                         tem_guia ? guia : NULL,
                                         rascunho, sizeof rascunho);
        sabia = gerou;
        if (!sabia && tem_guia) {
            snprintf(rascunho, sizeof rascunho, "%s", guia);
            sabia = 1;
        }
        confianca = sabia ? (gerou ? 0.5f : 0.8f) : 0.2f;
        snprintf(contexto, sizeof contexto, "%s", rascunho);
    }

    /* (4) Pensamento interno, com a melhor lembranca como contexto. */
    internal_process(brain->internal, input, contexto);
    brain->cognitive_state.internal_thought_active = 1;
    brain->cognitive_state.uncertainty =
        brain->internal->missing_knowledge ? 0.9f : 0.3f;

    /* (5) Autocorrecao: detecta problemas e corrige antes de responder. */
    problemas = self_correction_check(rascunho, input, confianca);
    if (problemas != ISSUE_NONE && rascunho[0] != '\0') {
        if (self_correction_fix(rascunho, confianca, corrigida,
                                sizeof corrigida) &&
            corrigida[0] != '\0') {
            snprintf(rascunho, sizeof rascunho, "%s", corrigida);
        }
    }

    /* (6) Sem resposta formulada: admite que nao sabe, com formalidade. */
    if (rascunho[0] == '\0') {
        snprintf(rascunho, sizeof rascunho,
                 "Não sei responder isso ainda, Senhor.");
        sabia = 0;
    }
    snprintf(out, out_size, "%s", rascunho);

    /* (7) Registra a interacao como episodio e submete a experiencia
     * ao motor de aprendizado (feedback da conversa). */
    snprintf(episodio, sizeof episodio,
             "Usuário: %.200s | Resposta: %.200s", input, rascunho);
    episodic_add(brain->episodic, episodio, brain->tick, 0.5f);
    experience_add(brain->experiences, input, EXP_FEEDBACK, 0.5f,
                   brain->tick);
    learning_submit_experience(brain->learning, input, EXP_FEEDBACK, 0.5f,
                               brain->tick);

    /* (8) Curiosidade funcional: se nao soube responder uma pergunta,
     * registra a pergunta como lacuna de conhecimento (com uma
     * intencao de aprendizado). A lacuna e resolvida quando um texto
     * lido depois trouxer a resposta. */
    if (!sabia) {
        auto_register_gap(brain, input);
    }

    /* (9) Metabolismo de volta ao repouso. */
    metabolism_set_state(brain->metabolism, MET_REST);
    metabolism_recover(brain->metabolism, 0.1f);
    brain->cognitive_state.verbal_thought_active = 1;
    return sabia;
}
