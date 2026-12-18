/* consolidation.c - Consolidacao da memoria (Etapa 3).
 * Organiza a memoria: reforca padroes importantes e transfere
 * episodios importantes para fatos semanticos. Um episodio vira
 * fato quando tem a forma "sujeito e objeto" (contem " e "). */
#include "memory/consolidation.h"
#include "language/text_polarity.h"

#include <string.h>

/* Importancia minima para um episodio virar fato semantico. */
#define CONSOLIDATE_MIN_IMPORTANCE 0.7f

/* Remove espacos e pontuacao final das bordas de s (in-place). */
static void trim_bordas(char *s) {
    size_t len = strlen(s);
    size_t ini = 0;

    while (ini < len && s[ini] == ' ') {
        ini++;
    }
    if (ini > 0) {
        memmove(s, s + ini, len - ini + 1);
        len -= ini;
    }
    while (len > 0) {
        char c = s[len - 1];
        if (c == ' ' || c == '.' || c == ',' || c == '!' || c == '?') {
            s[len - 1] = '\0';
            len--;
        } else {
            break;
        }
    }
}

/* Limpa o sujeito extraido de um episodio: tira o prefixo
 * "Aprendeu: " (episodios de aprendizado comecam assim), tira um
 * artigo inicial e fica so com a primeira palavra — a mesma regra do
 * extrator de fatos (o sujeito e o primeiro token que nao e artigo).
 * Sem isso, "Aprendeu: A capital da França é Paris" virava o fato
 * ("Aprendeu: A capital da França", é, "paris"), que nenhuma pergunta
 * encontra. */
static void limpar_sujeito(char *sujeito)
{
    static const char *prefixo = "Aprendeu: ";
    static const char *artigos[] = { "o ", "a ", "os ", "as ", "um ",
                                     "uma ", "uns ", "umas ", NULL };
    size_t tam = 0;
    size_t i = 0;
    char *espaco = NULL;

    tam = strlen(prefixo);
    if (strncmp(sujeito, prefixo, tam) == 0) {
        memmove(sujeito, sujeito + tam, strlen(sujeito + tam) + 1);
    }
    while (sujeito[0] == ' ') {
        memmove(sujeito, sujeito + 1, strlen(sujeito + 1) + 1);
    }
    for (i = 0; artigos[i] != NULL; i++) {
        tam = strlen(artigos[i]);
        if (strncmp(sujeito, artigos[i], tam) == 0) {
            memmove(sujeito, sujeito + tam, strlen(sujeito + tam) + 1);
            break;
        }
    }
    espaco = strchr(sujeito, ' ');
    if (espaco != NULL) {
        *espaco = '\0';
    }
}

unsigned int consolidation_run(DistributedMemory *dm, EpisodicMemory *em,
                               SemanticMemory *sm, unsigned long tick) {
    unsigned int consolidados = 0;
    unsigned int i = 0;

    (void)tick; /* o instante atual nao muda a regra desta versao */

    /* Reforca padroes importantes da memoria distribuida. */
    if (dm != NULL) {
        for (i = 0; i < dm->count; i++) {
            if (dm->patterns[i].importance >=
                CONSOLIDATE_MIN_IMPORTANCE) {
                distmem_strengthen(dm, dm->patterns[i].id, 0.05f);
                consolidados++;
            }
        }
    }

    /* Transfere episodios importantes para fatos semanticos. */
    if (em != NULL && sm != NULL) {
        for (i = 0; i < em->count; i++) {
            const char *texto = em->episodes[i].text;
            const char *meio = NULL;
            char sujeito[64];
            char objeto[64];
            size_t tam_sujeito = 0;

            if (em->episodes[i].importance <
                CONSOLIDATE_MIN_IMPORTANCE) {
                continue;
            }
            if (language_text_has_negation_marker(texto)) {
                continue;
            }
            meio = strstr(texto, " \xC3\xA9 ");
            if (meio == NULL) {
                continue;
            }
            tam_sujeito = (size_t)(meio - texto);
            if (tam_sujeito == 0 || tam_sujeito >= sizeof(sujeito)) {
                continue;
            }
            memcpy(sujeito, texto, tam_sujeito);
            sujeito[tam_sujeito] = '\0';
            strncpy(objeto, meio + 4, sizeof(objeto) - 1);
            objeto[sizeof(objeto) - 1] = '\0';
            trim_bordas(sujeito);
            trim_bordas(objeto);
            limpar_sujeito(sujeito);
            if (sujeito[0] == '\0' || objeto[0] == '\0') {
                continue;
            }
            if (semmem_add_fact(sm, sujeito, "é", objeto,
                                em->episodes[i].importance)) {
                consolidados++;
            }
        }
    }
    return consolidados;
}
