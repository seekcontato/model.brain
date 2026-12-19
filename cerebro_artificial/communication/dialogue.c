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
#include "communication/dialogue_dataset.h"

#include "core/brain.h"
#include "cognition/internal_thought.h"
#include "cognition/self_correction.h"
#include "cognition/verbal_thought.h"
#include "language/geracao.h"
#include "language/morphology.h"
#include "language/utf8_util.h"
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

static void normalizar_fala_conversacional(const char *texto, char *out,
                                           size_t out_size)
{
    char palavras[16][64];
    int quantidade = 0;
    int i = 0;
    size_t usado = 0;

    if (out == NULL || out_size == 0) {
        return;
    }
    out[0] = '\0';
    quantidade = extrair_palavras(texto, palavras, 16);
    for (i = 0; i < quantidade; i++) {
        size_t tamanho = strlen(palavras[i]);
        size_t espaco = usado > 0 ? 1u : 0u;

        if (usado + espaco + tamanho >= out_size) {
            break;
        }
        if (espaco > 0) {
            out[usado++] = ' ';
        }
        memcpy(out + usado, palavras[i], tamanho);
        usado += tamanho;
        out[usado] = '\0';
    }
}

/* Pontuacao e caixa nao mudam a intencao; apenas frases curtas completas
 * entram aqui, para nao classificar uma pergunta maior como saudacao. */
static int responder_saudacao(Brain *brain, const char *dobrada, char *out,
                              size_t out_size)
{
    char limpa[128];
    const char *intent = NULL;

    normalizar_fala_conversacional(dobrada, limpa, sizeof limpa);
    if (strcmp(limpa, "oi") == 0 || strcmp(limpa, "ola") == 0 ||
        strcmp(limpa, "e ai") == 0 || strcmp(limpa, "eai") == 0 ||
        strcmp(limpa, "eae") == 0 || strcmp(limpa, "hey") == 0 ||
        strcmp(limpa, "hello") == 0 || strcmp(limpa, "opa") == 0 ||
        strcmp(limpa, "fala") == 0 || strcmp(limpa, "fala ai") == 0 ||
        strcmp(limpa, "salve") == 0 || strcmp(limpa, "alo") == 0 ||
        strcmp(limpa, "saudacoes") == 0 ||
        strcmp(limpa, "bom te ver") == 0 ||
        strcmp(limpa, "que bom te ver") == 0 ||
        strcmp(limpa, "oi de novo") == 0 ||
        strcmp(limpa, "oi novamente") == 0 ||
        strcmp(limpa, "e ai pessoal") == 0 ||
        strcmp(limpa, "oi gente") == 0 ||
        strcmp(limpa, "prazer em te ver") == 0) {
        intent = "greeting";
    } else if (strcmp(limpa, "bom dia") == 0 ||
               strcmp(limpa, "bom dia tudo bem") == 0 ||
               strcmp(limpa, "bom dia tudo certo") == 0 ||
               strcmp(limpa, "oi bom dia") == 0 ||
               strcmp(limpa, "bom dia como vai") == 0 ||
               strcmp(limpa, "um otimo dia pra voce") == 0 ||
               strcmp(limpa, "um otimo dia para voce") == 0 ||
               strcmp(limpa, "bom dia senhor") == 0) {
        intent = "morning";
    } else if (strcmp(limpa, "boa tarde") == 0 ||
               strcmp(limpa, "boa tarde como voce esta") == 0 ||
               strcmp(limpa, "oi boa tarde") == 0 ||
               strcmp(limpa, "boa tarde tudo certo") == 0 ||
               strcmp(limpa, "uma boa tarde") == 0 ||
               strcmp(limpa, "boa tarde a voce") == 0) {
        intent = "afternoon";
    } else if (strcmp(limpa, "boa noite") == 0 ||
               strcmp(limpa, "oi boa noite") == 0 ||
               strcmp(limpa, "boa noite tudo bem") == 0 ||
               strcmp(limpa, "uma boa noite") == 0 ||
               strcmp(limpa, "boa noite como foi seu dia") == 0 ||
               strcmp(limpa, "boa noite vamos conversar") == 0) {
        intent = "night";
    }
    if (intent == NULL) {
        return 0;
    }
    if (brain != NULL && brain->dialogue_dataset != NULL &&
        dialogue_dataset_pick(brain->dialogue_dataset, intent, out,
                              (unsigned int)out_size)) {
        return 1;
    }
    if (strcmp(intent, "morning") == 0) {
        snprintf(out, out_size, "Bom dia, Senhor.");
    } else if (strcmp(intent, "afternoon") == 0) {
        snprintf(out, out_size, "Boa tarde, Senhor.");
    } else if (strcmp(intent, "night") == 0) {
        snprintf(out, out_size, "Boa noite, Senhor.");
    } else {
        snprintf(out, out_size, "Olá, Senhor.");
    }
    return 1;
}

/* Padrões explícitos de acompanhamento: são respostas conversacionais,
 * não dados semânticos nem confirmação dos fatos da memória. */
static int responder_dataset_conversacional(Brain *brain,
                                            const char *dobrada,
                                            char *out, size_t out_size)
{
    char limpa[128];
    const char *intent = NULL;

    if (brain == NULL || brain->dialogue_dataset == NULL ||
        dobrada == NULL || out == NULL || out_size == 0) {
        return 0;
    }
    normalizar_fala_conversacional(dobrada, limpa, sizeof limpa);
    if (strcmp(limpa, "nada") == 0 ||
        strcmp(limpa, "nada por enquanto") == 0 ||
        strcmp(limpa, "bem sei la") == 0 ||
        strcmp(limpa, "sei la") == 0 ||
        strcmp(limpa, "nao tenho nada em mente") == 0 ||
        strcmp(limpa, "to sem assunto") == 0 ||
        strcmp(limpa, "nao tenho assunto") == 0 ||
        strcmp(limpa, "nao sei o que dizer") == 0 ||
        strcmp(limpa, "so queria ficar de boa") == 0) {
        intent = "idle_nothing";
    } else if (strcmp(limpa, "tipo oq") == 0 ||
               strcmp(limpa, "tipo o que") == 0 ||
               strcmp(limpa, "que tipo de coisa") == 0 ||
               strcmp(limpa, "me da uma ideia") == 0 ||
               strcmp(limpa, "sobre o que a gente pode falar") == 0 ||
               strcmp(limpa, "sugere um assunto") == 0) {
        intent = "suggest_topics";
    } else if (strstr(dobrada, "nao entendi") != NULL ||
        strstr(dobrada, "nao compreendi") != NULL) {
        intent = "clarify";
    } else if (strstr(dobrada, "nao foi isso") != NULL ||
               strstr(dobrada, "entendeu errado") != NULL ||
               strstr(dobrada, "quis dizer outra coisa") != NULL ||
               strstr(dobrada, "minha pergunta era outra") != NULL ||
               strstr(dobrada, "nao era bem isso") != NULL ||
               strstr(dobrada, "me expressei mal") != NULL ||
               strstr(dobrada, "desviou do que perguntei") != NULL ||
               strstr(dobrada, "corrige essa parte") != NULL ||
               strstr(dobrada, "releia minha pergunta") != NULL ||
               strstr(dobrada, "respondeu outra coisa") != NULL) {
        intent = "correction";
    } else if (strstr(dobrada, "mais curto") != NULL ||
               strstr(dobrada, "resuma") != NULL ||
               strstr(dobrada, "resumir") != NULL ||
               strstr(dobrada, "resumo") != NULL ||
               strstr(dobrada, "mais resum") != NULL ||
               strstr(dobrada, "mais objetivo") != NULL ||
               strstr(dobrada, "so o essencial") != NULL ||
               strstr(dobrada, "sem tanta explicacao") != NULL ||
               strstr(dobrada, "uma frase") != NULL) {
        intent = "concise";
    } else if (strstr(dobrada, "mais contexto") != NULL ||
               strstr(dobrada, "mais detalhe") != NULL ||
               strstr(dobrada, "detalhad") != NULL ||
               strstr(dobrada, "explica melhor") != NULL ||
               strstr(dobrada, "fale mais") != NULL ||
               strstr(dobrada, "pode continuar") != NULL ||
               strstr(dobrada, "resposta mais completa") != NULL ||
               strstr(dobrada, "desenvolve") != NULL ||
               strstr(dobrada, "aprofund") != NULL ||
               strstr(dobrada, "entender melhor") != NULL ||
               strstr(dobrada, "continua") != NULL ||
               strstr(dobrada, "expande a resposta") != NULL ||
               strstr(dobrada, "mais detalhes") != NULL ||
               strstr(dobrada, "um pouco mais") != NULL ||
               strstr(dobrada, "com um exemplo") != NULL) {
        intent = "detail";
    } else if (strstr(dobrada, "pode esclarecer") != NULL ||
               strstr(dobrada, "ficou confuso") != NULL ||
               strstr(dobrada, "nao ficou claro") != NULL ||
               strstr(dobrada, "explica de novo") != NULL ||
               strstr(dobrada, "repete de outro jeito") != NULL ||
               strstr(dobrada, "nao acompanhei") != NULL ||
               strstr(dobrada, "me perdi nessa explicacao") != NULL ||
               strstr(dobrada, "o que voce quis dizer") != NULL) {
        intent = "clarify";
    }
    return intent != NULL &&
           dialogue_dataset_pick(brain->dialogue_dataset, intent, out,
                                 (unsigned int)out_size);
}

/* Esta forma e um pedido de sugestao, nao uma pergunta factual. Mantem o
 * exemplo de recomendacao de comida; perguntas factuais sem resposta passam
 * pelo caminho conservador em vez de receber texto autoregressivo incerto. */
static int pergunta_pede_sugestao(const char *texto)
{
    char dobrada[ENTRADA_DOBRADA_TAMANHO];
    char limpa[128];

    if (texto == NULL) {
        return 0;
    }
    dobrar_acentos(dobrada, sizeof dobrada, texto);
    normalizar_fala_conversacional(dobrada, limpa, sizeof limpa);
    return strcmp(limpa, "o que comer") == 0;
}

/* Fallback conversacional seguro: pergunta pelo sentido em vez de completar
 * uma alegacao que nao foi aprendida. */
static int responder_continuacao_segura(const char *dobrada, char *out,
                                        size_t out_size)
{
    char limpa[128];
    char palavras[16][64];
    int quantidade = 0;

    if (out == NULL || out_size == 0) {
        return 0;
    }
    out[0] = '\0';
    if (dobrada == NULL) {
        return 0;
    }
    normalizar_fala_conversacional(dobrada, limpa, sizeof limpa);
    quantidade = extrair_palavras(limpa, palavras, 16);
    if (quantidade == 0) {
        return 0;
    }
    if (quantidade == 1) {
        snprintf(out, out_size,
                 "Você mandou só uma palavra. O que gostaria de saber ou "
                 "comentar sobre ela? Se quiser, dê um pouco de contexto "
                 "que eu acompanho.");
    } else {
        snprintf(out, out_size,
                 "Ainda não entendi bem o que você quis dizer. Pode "
                 "reformular ou acrescentar um pouco de contexto? Quero "
                 "acompanhar sem adivinhar.");
    }
    return 1;
}

/* Responde a "oq foi?" somente quando o episodio imediatamente anterior
 * mostra que o proprio Brain pediu esclarecimento. A leitura ocorre dentro
 * do lock de brain_respond; conversas nao sao promovidas a fatos. */
static int responder_oq_foi_contextual(Brain *brain, const char *dobrada,
                                       char *out, size_t out_size)
{
    static const char marcador[] = " | Resposta: ";
    const Episode *ultimo = NULL;
    const char *cursor = NULL;
    const char *separador = NULL;
    const char *resposta = NULL;
    char limpa[128];
    char resposta_dobrada[256];

    if (brain == NULL || brain->episodic == NULL ||
        brain->episodic->count == 0 || dobrada == NULL || out == NULL ||
        out_size == 0) {
        return 0;
    }
    normalizar_fala_conversacional(dobrada, limpa, sizeof limpa);
    if (strcmp(limpa, "oq foi") != 0 &&
        strcmp(limpa, "o que foi") != 0 &&
        strcmp(limpa, "que foi") != 0) {
        return 0;
    }

    ultimo = &brain->episodic->episodes[brain->episodic->count - 1];
    cursor = ultimo->text;
    while ((cursor = strstr(cursor, marcador)) != NULL) {
        separador = cursor;
        cursor++;
    }
    if (separador == NULL) {
        return 0;
    }
    resposta = separador + sizeof marcador - 1;
    dobrar_acentos(resposta_dobrada, sizeof resposta_dobrada, resposta);
    if (strstr(resposta_dobrada,
               "pode reformular ou acrescentar um pouco de contexto") == NULL &&
        strstr(resposta_dobrada,
               "de um pouco de contexto que eu acompanho") == NULL) {
        return 0;
    }

    snprintf(out, out_size,
             "Eu só pedi mais contexto porque não entendi bem a mensagem "
             "anterior. Pode explicar o que você quis dizer?");
    return 1;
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

        if (!(fato->confidence > 0.0f)) {
            continue;
        }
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

/* Consulta fatos aprendidos. Apenas relações com transitividade explícita
 * ("é"/"são" e "faz parte de") permitem inferência encadeada; as demais
 * só aceitam correspondência direta.
 * Retorna 1 se sabe, -1 se reconheceu a consulta sem evidência e 0 se
 * não é um formato de fato que o extrator reconheça. */
static int responder_consulta_fato(Brain *brain, const char *input,
                                   char *out, size_t out_size,
                                   float *confidence)
{
    AutoFato fatos[2];
    int count;
    int i;

    if (brain == NULL || input == NULL || out == NULL || out_size == 0 ||
        !auto_eh_pergunta(input)) {
        return 0;
    }
    count = auto_extrair_fatos(input, fatos, 2);
    for (i = 0; i < count; i++) {
        float fato_confidence = 0.0f;
        unsigned int depth = 0;
        int result;

        /* Evita interpretar consultas como "qual é a capital...?" como
         * uma afirmação sobre a categoria chamada "qual". */
        if (strcmp(fatos[i].subject, "qual") == 0 ||
            strcmp(fatos[i].subject, "quais") == 0 ||
            strcmp(fatos[i].subject, "que") == 0 ||
            strcmp(fatos[i].subject, "quem") == 0 ||
            strcmp(fatos[i].subject, "como") == 0 ||
            strcmp(fatos[i].subject, "onde") == 0 ||
            strcmp(fatos[i].subject, "quando") == 0 ||
            strcmp(fatos[i].subject, "quanto") == 0 ||
            strcmp(fatos[i].subject, "quantos") == 0 ||
            strcmp(fatos[i].subject, "quantas") == 0) {
            continue;
        }
        result = semmem_entails(brain->semmem, fatos[i].subject,
                                fatos[i].relation, fatos[i].object,
                                &fato_confidence, &depth);
        if (result) {
            snprintf(out, out_size,
                     "Sim, Senhor: sei que %s %s %s (confiança %.0f%%, "
                     "%u elo%s).",
                     fatos[i].subject, fatos[i].relation, fatos[i].object,
                     (double)(fato_confidence * 100.0f), depth,
                     depth == 1 ? "" : "s");
            if (confidence != NULL) {
                *confidence = fato_confidence;
            }
            return 1;
        }
        snprintf(out, out_size,
                 "Ainda não tenho informação suficiente para afirmar "
                 "que %s %s %s, Senhor.",
                 fatos[i].subject, fatos[i].relation, fatos[i].object);
        if (confidence != NULL) {
            *confidence = 0.2f;
        }
        return -1;
    }
    return 0;
}

static int pergunta_termina_com_interrogacao_unica(const char *texto)
{
    const char *p = NULL;
    const char *interrogacao = NULL;
    unsigned int quantidade = 0;

    if (texto == NULL) {
        return 0;
    }
    for (p = texto; *p != '\0'; p++) {
        if (*p == '?') {
            interrogacao = p;
            quantidade++;
        } else if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' &&
                   !eh_letra_palavra((unsigned char)*p)) {
            return 0;
        }
    }
    if (quantidade != 1 || interrogacao == NULL) {
        return 0;
    }
    p = interrogacao;
    while (p > texto &&
           (p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\r' || p[-1] == '\n')) {
        p--;
    }
    if (p == texto || !eh_letra_palavra((unsigned char)p[-1])) {
        return 0;
    }
    for (p = interrogacao + 1; *p != '\0'; p++) {
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
            return 0;
        }
    }
    return 1;
}

/* Extrai o país apenas dos templates estritos reconhecidos pelas lacunas:
 * "qual é a capital de/do/da/dos/das X?", "qual a capital ...", a forma
 * sem artigo "qual capital de/do/da X?" e a elíptica "capital de/do/da/dos/das
 * X?"; X tem uma ou duas palavras. Variações que não casam exatamente são
 * recusadas se contiverem uma entidade conhecida, em vez de cair na busca
 * genérica e recuperar um fato parcial. */
static int extrair_pais_pergunta_capital(Brain *brain, const char *input,
                                         char *pais, size_t pais_size)
{
    char tokens[16][64];
    int n_tokens = 0;
    int i = 0;
    int indice_preposicao = 0;
    int inicio_pais = 0;
    int sem_artigo = 0;
    size_t usado = 0;

    if (input == NULL || pais == NULL || pais_size == 0) {
        return 0;
    }
    pais[0] = '\0';
    if (!pergunta_termina_com_interrogacao_unica(input)) {
        return 0;
    }
    n_tokens = auto_tokenizar(input, tokens, 16);
    if (n_tokens >= 3 && n_tokens <= 4 &&
        utf8_casecmp(tokens[0], "capital") == 0) {
        indice_preposicao = 1;
        inicio_pais = 2;
    } else {
        if (n_tokens < 4 || n_tokens >= 16 ||
            utf8_casecmp(tokens[0], "qual") != 0) {
            return 0;
        }
        if (n_tokens >= 6 && utf8_casecmp(tokens[1], "é") == 0 &&
            utf8_casecmp(tokens[2], "a") == 0 &&
            utf8_casecmp(tokens[3], "capital") == 0) {
            indice_preposicao = 4;
            inicio_pais = 5;
        } else if (utf8_casecmp(tokens[1], "a") == 0 &&
                   utf8_casecmp(tokens[2], "capital") == 0) {
            indice_preposicao = 3;
            inicio_pais = 4;
        } else if (utf8_casecmp(tokens[1], "capital") == 0) {
            indice_preposicao = 2;
            inicio_pais = 3;
            sem_artigo = 1;
        } else {
            return 0;
        }
    }
    if (n_tokens <= inicio_pais || n_tokens - inicio_pais > 2) {
        return 0;
    }
    if (sem_artigo) {
        if (utf8_casecmp(tokens[indice_preposicao], "de") != 0 &&
             utf8_casecmp(tokens[indice_preposicao], "do") != 0 &&
             utf8_casecmp(tokens[indice_preposicao], "da") != 0) {
            return 0;
        }
    } else if (utf8_casecmp(tokens[indice_preposicao], "de") != 0 &&
               utf8_casecmp(tokens[indice_preposicao], "do") != 0 &&
               utf8_casecmp(tokens[indice_preposicao], "da") != 0 &&
               utf8_casecmp(tokens[indice_preposicao], "dos") != 0 &&
               utf8_casecmp(tokens[indice_preposicao], "das") != 0) {
        return 0;
    }
    for (i = 0; i < n_tokens; i++) {
        if (strlen(tokens[i]) >= sizeof tokens[i] - 1) {
            return 0;
        }
    }
    for (i = inicio_pais; i < n_tokens; i++) {
        size_t tamanho = strlen(tokens[i]);
        size_t espaco = usado > 0 ? 1u : 0u;

        if (usado + espaco + tamanho >= pais_size) {
            pais[0] = '\0';
            return 0;
        }
        if (espaco > 0) {
            pais[usado++] = ' ';
        }
        memcpy(pais + usado, tokens[i], tamanho);
        usado += tamanho;
    }
    pais[usado] = '\0';
    /* Se a frase contém o nome de uma entidade já tipada seguido de outro
     * token, não absorve esse sufixo como parte do nome Country. Preserva
     * países compostos quando a frase inteira tem tipo Country. */
    if (n_tokens - inicio_pais == 2 && brain != NULL &&
        brain->semmem != NULL &&
        semmem_entity_type(brain->semmem, pais) != SEMANTIC_ENTITY_COUNTRY &&
        semmem_entity_type(brain->semmem, tokens[inicio_pais]) !=
            SEMANTIC_ENTITY_UNKNOWN) {
        pais[0] = '\0';
        return 0;
    }
    return usado > 0;
}

static int entidade_tem_tipo_explicito_nao_pais(const SemanticMemory *sm,
                                                const char *entidade)
{
    unsigned int i = 0;

    if (sm == NULL || entidade == NULL) {
        return 1;
    }
    for (i = 0; i < sm->count; i++) {
        const Fact *fato = &sm->facts[i];

        if (fato->confidence > 0.0f &&
            utf8_casecmp(fato->subject, entidade) == 0 &&
            fato->subject_type != SEMANTIC_ENTITY_UNKNOWN &&
            fato->subject_type != SEMANTIC_ENTITY_COUNTRY) {
            return 1;
        }
    }
    return 0;
}

/* 0 sem vínculo, 1 com destino único, -1 para vínculo ambíguo/inválido. */
static int encontrar_destino_sigla(const SemanticMemory *sm,
                                   const char *sigla, char *destino,
                                   size_t destino_size)
{
    unsigned int i = 0;
    int encontrado = 0;

    if (sm == NULL || sigla == NULL || destino == NULL || destino_size == 0) {
        return -1;
    }
    destino[0] = '\0';
    for (i = 0; i < sm->count; i++) {
        const Fact *fato = &sm->facts[i];

        if (fato->confidence <= 0.0f ||
            utf8_casecmp(fato->relation,
                         SEMANTIC_RELATION_COUNTRY_ALIAS) != 0 ||
            utf8_casecmp(fato->subject, sigla) != 0) {
            continue;
        }
        if (fato->object[0] == '\0' ||
            strlen(fato->object) >= destino_size) {
            return -1;
        }
        if (encontrado) {
            if (utf8_casecmp(destino, fato->object) != 0) {
                return -1;
            }
        } else {
            snprintf(destino, destino_size, "%s", fato->object);
            encontrado = 1;
        }
    }
    return encontrado;
}

/* Resolve somente o nome consultado ou um alias direto, único e cujo destino
 * Country não seja, por sua vez, outro alias. Não promove o tipo do alias. */
static int resolver_pais_capital(const SemanticMemory *sm,
                                 const char *consultado, char *canonico,
                                 size_t canonico_size, int *usou_alias)
{
    char destino[64];
    char destino_encadeado[64];
    int estado_alias = 0;

    if (usou_alias != NULL) {
        *usou_alias = 0;
    }
    if (sm == NULL || consultado == NULL || consultado[0] == '\0' ||
        canonico == NULL || canonico_size == 0 ||
        entidade_tem_tipo_explicito_nao_pais(sm, consultado)) {
        return 0;
    }
    estado_alias = encontrar_destino_sigla(sm, consultado, destino,
                                           sizeof destino);
    if (estado_alias == 0) {
        if (semmem_entity_type(sm, consultado) != SEMANTIC_ENTITY_COUNTRY ||
            strlen(consultado) >= canonico_size) {
            return 0;
        }
        snprintf(canonico, canonico_size, "%s", consultado);
        return 1;
    }
    if (estado_alias != 1 || utf8_casecmp(destino, consultado) == 0 ||
        semmem_entity_type(sm, destino) != SEMANTIC_ENTITY_COUNTRY ||
        entidade_tem_tipo_explicito_nao_pais(sm, destino) ||
        encontrar_destino_sigla(sm, destino, destino_encadeado,
                                sizeof destino_encadeado) != 0 ||
        strlen(destino) >= canonico_size) {
        return 0;
    }
    snprintf(canonico, canonico_size, "%s", destino);
    if (usou_alias != NULL) {
        *usou_alias = 1;
    }
    return 1;
}

static int token_igual_ignorando_acentos(const char *token,
                                         const char *esperado)
{
    char sem_acentos[64];

    if (token == NULL || esperado == NULL) {
        return 0;
    }
    dobrar_acentos(sem_acentos, sizeof sem_acentos, token);
    return strcmp(sem_acentos, esperado) == 0;
}

static int entidade_conhecida_para_capital(const SemanticMemory *sm,
                                           const char *entidade)
{
    char destino[64];

    if (sm == NULL || entidade == NULL || entidade[0] == '\0') {
        return 0;
    }
    if (semmem_entity_type(sm, entidade) != SEMANTIC_ENTITY_UNKNOWN ||
        entidade_tem_tipo_explicito_nao_pais(sm, entidade)) {
        return 1;
    }
    return encontrar_destino_sigla(sm, entidade, destino, sizeof destino) != 0;
}

/* Identifica uma consulta quase igual a um template de capital. A gramática
 * normal continua estrita; este caminho só impede que erros de acento,
 * pontuação, prefixo/sufixo de entidade ou contexto maior que dois tokens
 * escapem para uma resposta factual genérica. */
static int pergunta_capital_modificada_com_entidade(Brain *brain,
                                                    const char *input)
{
    char tokens[16][64];
    int n_tokens = 0;
    int indice_preposicao = 0;
    int inicio_entidade = 0;
    int i = 0;

    if (brain == NULL || brain->semmem == NULL || input == NULL) {
        return 0;
    }
    n_tokens = auto_tokenizar(input, tokens, 16);
    if (n_tokens < 3) {
        return 0;
    }
    if (token_igual_ignorando_acentos(tokens[0], "capital")) {
        indice_preposicao = 1;
        inicio_entidade = 2;
    } else if (token_igual_ignorando_acentos(tokens[0], "qual")) {
        if (n_tokens >= 6 &&
            token_igual_ignorando_acentos(tokens[1], "e") &&
            token_igual_ignorando_acentos(tokens[2], "a") &&
            token_igual_ignorando_acentos(tokens[3], "capital")) {
            indice_preposicao = 4;
            inicio_entidade = 5;
        } else if (n_tokens >= 5 &&
                   token_igual_ignorando_acentos(tokens[1], "a") &&
                   token_igual_ignorando_acentos(tokens[2], "capital")) {
            indice_preposicao = 3;
            inicio_entidade = 4;
        } else if (n_tokens >= 4 &&
                   token_igual_ignorando_acentos(tokens[1], "capital")) {
            indice_preposicao = 2;
            inicio_entidade = 3;
        } else {
            return 0;
        }
    } else {
        return 0;
    }
    if (indice_preposicao >= n_tokens || inicio_entidade >= n_tokens) {
        return 0;
    }
    if (!token_igual_ignorando_acentos(tokens[indice_preposicao], "de") &&
        !token_igual_ignorando_acentos(tokens[indice_preposicao], "do") &&
        !token_igual_ignorando_acentos(tokens[indice_preposicao], "da") &&
        !token_igual_ignorando_acentos(tokens[indice_preposicao], "dos") &&
        !token_igual_ignorando_acentos(tokens[indice_preposicao], "das")) {
        return 0;
    }
    if (n_tokens - inicio_entidade > 2) {
        return 1;
    }

    for (i = inicio_entidade; i < n_tokens; i++) {
        int quantidade = 0;

        for (quantidade = 1; quantidade <= 2 && i + quantidade <= n_tokens;
             quantidade++) {
            char entidade[64];
            size_t usado = 0;
            int j = 0;

            entidade[0] = '\0';
            for (j = i; j < i + quantidade; j++) {
                size_t tamanho = strlen(tokens[j]);
                size_t espaco = usado > 0 ? 1u : 0u;

                if (usado + espaco + tamanho >= sizeof entidade) {
                    usado = sizeof entidade;
                    break;
                }
                if (espaco > 0) {
                    entidade[usado++] = ' ';
                }
                memcpy(entidade + usado, tokens[j], tamanho);
                usado += tamanho;
            }
            if (usado >= sizeof entidade) {
                continue;
            }
            entidade[usado] = '\0';
            if (entidade_conhecida_para_capital(brain->semmem, entidade)) {
                return 1;
            }
        }
    }
    return 0;
}

/* Localiza apenas respostas sustentadas por uma mesma frase aprendida no
 * padrão "A capital de X é Y", com X explicitamente Country e Y City.
 * Retorna 0 sem candidato, 1 para um candidato único e 2 para conflito. */
static int buscar_capital_tipada(Brain *brain, const char *pais,
                                 const char *alias,
                                 const char **frase_capital)
{
    char candidato_canonico[64] = "";
    char candidato_alias[64] = "";
    const char *frase_canonica = NULL;
    int alias_com_objeto_sem_tipo_city = 0;
    unsigned int i = 0;

    if (frase_capital != NULL) {
        *frase_capital = NULL;
    }
    if (brain == NULL || brain->episodic == NULL || brain->semmem == NULL ||
        pais == NULL || pais[0] == '\0' ||
        semmem_entity_type(brain->semmem, pais) != SEMANTIC_ENTITY_COUNTRY) {
        return 0;
    }
    for (i = 0; i < brain->episodic->count; i++) {
        const Episode *episodio = &brain->episodic->episodes[i];
        AutoFato fatos[2];
        int n_fatos = 0;

        if (strncmp(episodio->text, "Aprendeu: ", 10) != 0) {
            continue;
        }
        n_fatos = auto_extrair_fatos(episodio->text + 10, fatos, 2);
        if (n_fatos != 2 ||
            utf8_casecmp(fatos[0].subject, "capital") != 0 ||
            utf8_casecmp(fatos[0].relation, "é") != 0 ||
            utf8_casecmp(fatos[1].subject, "capital") != 0 ||
            strcmp(fatos[1].relation, "de") != 0) {
            continue;
        }
        if (utf8_casecmp(fatos[1].object, pais) == 0) {
            if (semmem_entity_type(brain->semmem, fatos[0].object) !=
                SEMANTIC_ENTITY_CITY) {
                continue;
            }
            if (candidato_canonico[0] == '\0') {
                snprintf(candidato_canonico, sizeof candidato_canonico, "%s",
                         fatos[0].object);
                frase_canonica = episodio->text + 10;
            } else if (utf8_casecmp(candidato_canonico,
                                    fatos[0].object) != 0) {
                return 2;
            }
        } else if (alias != NULL && alias[0] != '\0' &&
                   utf8_casecmp(fatos[1].object, alias) == 0) {
            if (semmem_entity_type(brain->semmem, fatos[0].object) !=
                SEMANTIC_ENTITY_CITY) {
                alias_com_objeto_sem_tipo_city = 1;
                continue;
            }
            if (candidato_alias[0] == '\0') {
                snprintf(candidato_alias, sizeof candidato_alias, "%s",
                         fatos[0].object);
            } else if (utf8_casecmp(candidato_alias, fatos[0].object) != 0) {
                return 2;
            }
        }
    }
    if (candidato_canonico[0] == '\0' || alias_com_objeto_sem_tipo_city) {
        return 0;
    }
    if (candidato_alias[0] != '\0' &&
        utf8_casecmp(candidato_canonico, candidato_alias) != 0) {
        return 2;
    }
    if (frase_capital != NULL) {
        *frase_capital = frase_canonica;
    }
    return 1;
}

static int responder_capital_tipada(Brain *brain, const char *input,
                                    char *out, size_t out_size,
                                    int *sabia)
{
    const char *frase_capital = NULL;
    char pais[64];
    char pais_canonico[64];
    int usou_alias = 0;
    int resultado = 0;

    if (out == NULL || out_size == 0) {
        return 0;
    }
    if (!extrair_pais_pergunta_capital(brain, input, pais, sizeof pais)) {
        if (!pergunta_capital_modificada_com_entidade(brain, input)) {
            return 0;
        }
        snprintf(out, out_size,
                 "Não sei responder isso ainda, Senhor: a consulta de capital "
                 "precisa usar o nome exato do país ou alias e um único '?' "
                 "final.");
        if (sabia != NULL) {
            *sabia = 0;
        }
        return 1;
    }
    if (brain == NULL || brain->semmem == NULL ||
        !resolver_pais_capital(brain->semmem, pais, pais_canonico,
                               sizeof pais_canonico, &usou_alias)) {
        snprintf(out, out_size,
                 "Não sei responder isso ainda, Senhor: não há uma declaração "
                 "explícita de que o termo consultado seja um país.");
        if (sabia != NULL) {
            *sabia = 0;
        }
        return 1;
    }
    resultado = buscar_capital_tipada(brain, pais_canonico,
                                      usou_alias ? pais : NULL,
                                      &frase_capital);
    if (resultado == 0) {
        snprintf(out, out_size,
                 "Não sei responder isso ainda, Senhor: falta um fato de "
                 "capital com uma cidade explicitamente tipada.");
        if (sabia != NULL) {
            *sabia = 0;
        }
        return 1;
    }
    if (resultado == 2) {
        snprintf(out, out_size,
                 "Encontrei mais de uma cidade explicitamente associada a essa "
                 "capital; não vou escolher uma sem evidência adicional, Senhor.");
    } else {
        size_t tamanho = strlen(frase_capital);
        const char *pontuacao =
            tamanho > 0 && strchr(".!?", frase_capital[tamanho - 1]) != NULL
                ? ""
                : ".";

        snprintf(out, out_size, "%s%s", frase_capital, pontuacao);
    }
    if (sabia != NULL) {
        *sabia = resultado == 1;
    }
    return 1;
}

static void montar_fatos_para_raciocinio(Brain *brain, char *fatos,
                                         size_t fatos_tamanho)
{
    unsigned int i = 0;

    if (fatos == NULL || fatos_tamanho == 0) {
        return;
    }
    fatos[0] = '\0';
    if (brain == NULL || brain->semmem == NULL) {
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

int dialogue_reasoning_respond(Brain *brain, const char *input, char *out,
                               size_t out_size)
{
    char fatos[2048];
    char dobrada[ENTRADA_DOBRADA_TAMANHO];
    char conclusao[1024];
    AutoFato consultas[2];
    float confianca = 0.0f;
    unsigned int profundidade = 0;
    int n_consultas = 0;
    int sabe = 0;
    int resultado = 0;
    int i = 0;

    if (out != NULL && out_size > 0) {
        out[0] = '\0';
    }
    if (brain == NULL || input == NULL || out == NULL || out_size == 0) {
        return 0;
    }

    pthread_mutex_lock(&brain->lock);
    /* Perguntas de capital devem usar o mesmo tipo, alias, evidência e regra
     * conservadora para múltiplos candidatos do caminho de diálogo. */
    if (responder_capital_tipada(brain, input, out, out_size, &sabe)) {
        resultado = sabe;
        goto fim;
    }
    dobrar_acentos(dobrada, sizeof dobrada, input);
    if (responder_dataset_conversacional(brain, dobrada, out, out_size)) {
        resultado = 1;
        goto fim;
    }

    n_consultas = auto_extrair_fatos(input, consultas, 2);
    for (i = 0; i < n_consultas; i++) {
        if (strcmp(consultas[i].subject, "qual") == 0 ||
            strcmp(consultas[i].subject, "que") == 0 ||
            strcmp(consultas[i].subject, "quem") == 0) {
            continue;
        }
        if (!semmem_entails(brain->semmem, consultas[i].subject,
                            consultas[i].relation, consultas[i].object,
                            &confianca, &profundidade)) {
            snprintf(out, out_size,
                     "Ainda não tenho evidência suficiente para concluir "
                     "isso, Senhor.");
            goto fim;
        }
        snprintf(out, out_size,
                 "Senhor, posso concluir que %s %s %s (confiança %.0f%%, "
                 "%u elo%s).",
                 consultas[i].subject, consultas[i].relation,
                 consultas[i].object, (double)(confianca * 100.0f),
                 profundidade, profundidade == 1 ? "" : "s");
        resultado = 1;
        goto fim;
    }

    montar_fatos_para_raciocinio(brain, fatos, sizeof fatos);
    if (!reasoning_solve(input, fatos, conclusao, (int)sizeof conclusao,
                         &confianca, &sabe) || !sabe) {
        snprintf(out, out_size,
                 "Não sei responder isso ainda, Senhor.");
        goto fim;
    }
    snprintf(out, out_size,
             "Senhor, com base no que sei (confiança %.0f%%): %s",
             (double)(confianca * 100.0f), conclusao);
    resultado = 1;

fim:
    pthread_mutex_unlock(&brain->lock);
    return resultado;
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
    /* A resposta le memórias e o preditor e também acrescenta episódios.
     * Compartilha o lock global com aprendizado, ticks e checkpoints. */
    pthread_mutex_lock(&brain->lock);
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
    if (responder_saudacao(brain, dobrada, rascunho, sizeof rascunho) ||
        responder_identidade(dobrada, rascunho, sizeof rascunho)) {
        sabia = 1;
        confianca = 0.9f;
        snprintf(contexto, sizeof contexto, "%s", rascunho);
    } else if (responder_oq_foi_contextual(brain, dobrada, rascunho,
                                           sizeof rascunho)) {
        sabia = 1;
        confianca = 0.85f;
        snprintf(contexto, sizeof contexto, "%s", rascunho);
    } else if (responder_capital_tipada(brain, entrada, rascunho,
                                        sizeof rascunho, &sabia)) {
        confianca = sabia ? 0.9f : 0.2f;
        snprintf(contexto, sizeof contexto, "%s", rascunho);
    } else {
        int resultado_fato = responder_consulta_fato(
            brain, entrada, rascunho, sizeof rascunho, &confianca);
        if (resultado_fato != 0) {
            sabia = resultado_fato > 0;
            snprintf(contexto, sizeof contexto, "%s", rascunho);
        } else if (responder_dataset_conversacional(
                       brain, dobrada, rascunho, sizeof rascunho)) {
            sabia = 1;
            confianca = 0.85f;
            snprintf(contexto, sizeof contexto, "%s", rascunho);
        } else if (auto_eh_pergunta(entrada) &&
                   !pergunta_pede_sugestao(entrada)) {
            char evidencia[RESPOSTA_TAMANHO];

            if (buscar_melhor_resposta(brain, entrada, evidencia,
                                       sizeof evidencia)) {
                snprintf(rascunho, sizeof rascunho, "%s", evidencia);
                sabia = 1;
                confianca = 0.8f;
            } else {
                snprintf(rascunho, sizeof rascunho,
                         "Ainda não tenho informação suficiente para "
                         "responder isso, Senhor. Pode reformular ou dar "
                         "mais contexto? Prefiro não adivinhar um fato.");
                sabia = 0;
                confianca = 0.2f;
            }
            snprintf(contexto, sizeof contexto, "%s", rascunho);
        } else {
        /* (3) AUTORREGRESSIVO PRIMEIRO para falas e pedidos abertos:
         * perguntas desconhecidas sem suporte foram recusadas acima.
         * A melhor lembranca guia a geracao; se a geracao falhar, a
         * lembranca ainda pode responder diretamente. */
        int gerou = 0;
        int tem_guia = 0;
        char guia[RESPOSTA_TAMANHO];

        tem_guia = buscar_melhor_resposta(brain, entrada, guia,
                                          sizeof guia);
        /* Fallback para preditor vazio. A carga de checkpoint ja
         * reconstrói os pares a partir dos episodios; aqui cobre um
         * cerebro novo ou um estado esvaziado por outro caminho. */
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
        if (!sabia && responder_continuacao_segura(
                          dobrada, rascunho, sizeof rascunho)) {
            sabia = 1;
        }
        confianca = gerou ? 0.5f : (tem_guia ? 0.8f : 0.3f);
        snprintf(contexto, sizeof contexto, "%s", rascunho);
        }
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

    /* (7) Registra a interacao como episodio e como evento neutro no log.
     * A entrada, por si so, nao e confirmacao nem recompensa do usuario. */
    snprintf(episodio, sizeof episodio,
             "Usuário: %.200s | Resposta: %.200s", input, rascunho);
    episodic_add(brain->episodic, episodio, brain->tick, 0.5f);
    experience_add(brain->experiences, input, EXP_INTERACTION, 0.0f,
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
    pthread_mutex_unlock(&brain->lock);
    return sabia;
}
