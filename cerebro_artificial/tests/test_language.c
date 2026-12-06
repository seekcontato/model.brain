/* test_language.c - Testes da Etapa 2 (linguagem) e Etapa 5 parcial
 * (autorregressao e geracao de palavras).
 * Compilar: gcc -std=c11 -Wall -Wextra -I .. test_language.c \
 *   ../language/breg_alphabet.c ../language/character_network.c \
 *   ../language/lexical_network.c ../language/morphology.c \
 *   ../language/semantic_network.c ../language/syntax_network.c \
 *   ../language/word_generator.c ../language/autoregressive.c -lm
 * Rodar: ./test_language */
#include <stdio.h>
#include <string.h>

#include "language/autoregressive.h"
#include "language/breg_alphabet.h"
#include "language/character_network.h"
#include "language/lexical_network.h"
#include "language/morphology.h"
#include "language/semantic_network.h"
#include "language/syntax_network.h"
#include "language/word_generator.h"

static int passados = 0;
static int falhados = 0;

#define TEST(cond)                                                     \
    do {                                                               \
        if (cond) {                                                    \
            passados++;                                                \
        } else {                                                       \
            falhados++;                                                \
            printf("FALHOU: %s (linha %d)\n", #cond, __LINE__);       \
        }                                                              \
    } while (0)

/* Devolve o ID Breg de um caractere ASCII simples. */
static int id_de(char c) {
    char s[2];
    int consumido = 0;
    s[0] = c;
    s[1] = '\0';
    return breg_encode_char(s, &consumido);
}

static void testa_breg(void) {
    int ids[64];
    char texto[128];
    int n = 0;
    int consumido = 0;

    printf("== alfabeto Breg ==\n");
    /* IDs exatos do contrato. */
    TEST(id_de(' ') == 0);
    TEST(id_de('\n') == 1);
    TEST(id_de('.') == 2);
    TEST(id_de(',') == 3);
    TEST(id_de('-') == 12);
    TEST(id_de('0') == 13);
    TEST(id_de('9') == 22);
    TEST(id_de('a') == 23);
    TEST(id_de('z') == 48);
    /* Maiusculas viram minusculas. */
    TEST(id_de('A') == 23);
    TEST(id_de('Z') == 48);
    /* Acentos. */
    TEST(breg_encode_char("\xC3\xA1", &consumido) == 49); /* a */
    TEST(breg_encode_char("\xC3\xA3", &consumido) == 52); /* a */
    TEST(breg_encode_char("\xC3\xA9", &consumido) == 53); /* e */
    TEST(breg_encode_char("\xC3\xA7", &consumido) == 61); /* c */
    TEST(breg_encode_char("\xC3\x81", &consumido) == 49); /* A */
    /* Fora do alfabeto. */
    TEST(breg_encode_char("@", &consumido) == -1);
    TEST(breg_encode_char("#", &consumido) == -1);
    /* Ida e volta com acentos. */
    n = breg_encode_text("cora\xC3\xA7\xC3\xA3o", ids, 64);
    TEST(n == 7);
    TEST(breg_decode_ids(ids, n, texto, sizeof(texto)) == 9);
    TEST(strcmp(texto, "cora\xC3\xA7\xC3\xA3o") == 0);
    n = breg_encode_text("Ol\xC3\xA1, mundo!", ids, 64);
    TEST(n == 11);
    TEST(breg_decode_ids(ids, n, texto, sizeof(texto)) > 0);
    TEST(strcmp(texto, "ol\xC3\xA1, mundo!") == 0);
    /* Decodificacao de um ID. */
    {
        int nb = breg_decode_id(49, texto, sizeof(texto));
        TEST(nb == 2);
        texto[nb] = '\0';
        TEST(strcmp(texto, "\xC3\xA1") == 0);
    }
    TEST(breg_decode_id(62, texto, sizeof(texto)) == -1);
    TEST(breg_decode_id(-1, texto, sizeof(texto)) == -1);
    /* Classificacao. */
    TEST(breg_is_valid_id(0) == 1);
    TEST(breg_is_valid_id(61) == 1);
    TEST(breg_is_valid_id(62) == 0);
    TEST(breg_is_vowel_id(23) == 1);  /* a */
    TEST(breg_is_vowel_id(49) == 1);  /* a agudo */
    TEST(breg_is_vowel_id(61) == 0);  /* c nao e vogal */
    TEST(breg_is_vowel_id(24) == 0);  /* b */
    TEST(breg_is_accent_id(49) == 1);
    TEST(breg_is_accent_id(61) == 1);
    TEST(breg_is_accent_id(23) == 0);
    TEST(strcmp(breg_char_name(0), "espaco") == 0);
    TEST(strcmp(breg_char_name(49), "a agudo") == 0);
    TEST(strcmp(breg_char_name(61), "c cedilha") == 0);
}

static void testa_charnet(void) {
    CharNetwork *cn = charnet_create();
    int top_ids[5];
    float top_probs[5];
    int n = 0;

    printf("== rede de caracteres ==\n");
    TEST(cn != NULL);
    charnet_train_text(cn, "cachorro cachorro cachorro casa");
    TEST(charnet_transition_count(cn, id_de('c'), id_de('a')) == 4);
    TEST(charnet_transition_count(cn, id_de('a'), id_de('c')) == 3);
    TEST(charnet_transition_count(cn, id_de('x'), id_de('a')) == 0);
    TEST(cn->total_chars > 0);
    n = charnet_predict_next(cn, id_de('c'), top_ids, top_probs, 5);
    TEST(n > 0);
    TEST(top_ids[0] == id_de('a'));
    /* De 'c' sai 'a' 4 vezes e 'h' 3 vezes: 4/7. */
    TEST(top_probs[0] > 0.57f && top_probs[0] < 0.58f);
    /* Sem treino para o ID, nao ha previsao. */
    n = charnet_predict_next(cn, id_de('q'), top_ids, top_probs, 5);
    TEST(n == 0);
    charnet_destroy(cn);
}

static void testa_lexico(void) {
    Lexicon *lex = lexicon_create();
    WordEntry *w = NULL;
    unsigned long id1 = 0;
    unsigned long id2 = 0;

    printf("== rede lexical ==\n");
    TEST(lex != NULL);
    id1 = lexicon_add_word(lex, "Cachorro");
    id2 = lexicon_add_word(lex, "cachorro");
    TEST(id1 != 0 && id1 == id2); /* normaliza e reusa o ID */
    w = lexicon_find(lex, "CACHORRO");
    TEST(w != NULL && w->uses == 2);
    TEST(w != NULL && w->strength > 0.5f); /* repetir reforca */
    TEST(lexicon_find_by_id(lex, id1) == w);
    TEST(lexicon_find(lex, "inexistente") == NULL);
    TEST(lexicon_find_by_id(lex, 999999) == NULL);
    lexicon_learn_text(lex, "O cachorro corre no parque, e o gato dorme.");
    TEST(lexicon_contains(lex, "corre") == 1);
    TEST(lexicon_contains(lex, "parque") == 1);
    TEST(lexicon_contains(lex, "gato") == 1);
    TEST(lexicon_contains(lex, "e") == 1);
    TEST(lexicon_count(lex) == 8); /* cachorro, o, corre, no, parque, e, gato, dorme */
    TEST(lexicon_add_word(lex, "") == 0);
    TEST(lexicon_add_word(NULL, "x") == 0);
    lexicon_destroy(lex);
}

static void testa_morfologia(void) {
    char silabas[8][16];
    char out[64];
    int n = 0;

    printf("== morfologia ==\n");
    n = morph_split_syllables("cachorro", silabas, 8);
    TEST(n == 3);
    TEST(strcmp(silabas[0], "ca") == 0);
    TEST(strcmp(silabas[1], "chor") == 0);
    TEST(strcmp(silabas[2], "ro") == 0);
    n = morph_split_syllables("casa", silabas, 8);
    TEST(n == 2);
    TEST(strcmp(silabas[0], "ca") == 0);
    TEST(strcmp(silabas[1], "sa") == 0);
    n = morph_split_syllables("parque", silabas, 8);
    TEST(n == 2);
    TEST(strcmp(silabas[0], "par") == 0);
    TEST(strcmp(silabas[1], "que") == 0);
    morph_prefix("cachorro", 3, out, sizeof(out));
    TEST(strcmp(out, "cac") == 0);
    morph_suffix("cachorro", 3, out, sizeof(out));
    TEST(strcmp(out, "rro") == 0);
    morph_prefix("cora\xC3\xA7\xC3\xA3o", 3, out, sizeof(out));
    TEST(strcmp(out, "cor") == 0);
    morph_suffix("cora\xC3\xA7\xC3\xA3o", 3, out, sizeof(out));
    TEST(strcmp(out, "\xC3\xA7\xC3\xA3o") == 0);
    morph_stem("cachorro", out, sizeof(out));
    TEST(strcmp(out, "cachorr") == 0);
    morph_stem("cantando", out, sizeof(out));
    TEST(strcmp(out, "cant") == 0);
    morph_stem("casa", out, sizeof(out));
    TEST(strcmp(out, "cas") == 0);
    morph_stem("cora\xC3\xA7\xC3\xA3o", out, sizeof(out));
    TEST(strcmp(out, "cora") == 0);
    morph_stem("rapidamente", out, sizeof(out));
    TEST(strcmp(out, "rapida") == 0);
    TEST(morph_is_infinitive("cantar") == 1);
    TEST(morph_is_infinitive("comer") == 1);
    TEST(morph_is_infinitive("partir") == 1);
    TEST(morph_is_infinitive("casa") == 0);
    TEST(morph_is_infinitive("corre") == 0);
}

static void testa_semantica(void) {
    SemanticNet *sn = semnet_create();
    char relacionados[8][64];
    int n = 0;
    int i = 0;
    int achou_animal = 0;
    int achou_cachorro = 0;

    printf("== rede semantica ==\n");
    TEST(sn != NULL);
    semnet_learn_sentence(sn, "cachorro \xC3\xA9 animal");
    TEST(semnet_concept_count(sn) == 2);
    TEST(semnet_relation_count(sn) == 1);
    TEST(semnet_find_concept(sn, "cachorro") != NULL);
    TEST(semnet_find_concept(sn, "animal") != NULL);
    n = semnet_related(sn, "cachorro", relacionados, 8);
    TEST(n == 1);
    TEST(strcmp(relacionados[0], "animal") == 0);
    semnet_learn_sentence(sn, "gato e cachorro");
    TEST(semnet_relation_count(sn) == 2);
    n = semnet_related(sn, "gato", relacionados, 8);
    for (i = 0; i < n; i++) {
        if (strcmp(relacionados[i], "cachorro") == 0) {
            achou_cachorro = 1;
        }
    }
    TEST(achou_cachorro == 1);
    /* Relacao repetida nao duplica. */
    semnet_learn_sentence(sn, "cachorro \xC3\xA9 animal");
    TEST(semnet_relation_count(sn) == 2);
    /* Conceito repetido reusa o ID. */
    TEST(semnet_add_concept(sn, "Cachorro") ==
         semnet_find_concept(sn, "cachorro")->id);
    n = semnet_related(sn, "inexistente", relacionados, 8);
    TEST(n == 0);
    (void)achou_animal;
    semnet_destroy(sn);
}

static void testa_sintaxe(void) {
    char palavras[8][64];
    char frase[128];
    int n = 0;

    printf("== sintaxe ==\n");
    n = syntax_split_words("o cachorro corre no parque", palavras, 8);
    TEST(n == 5);
    TEST(strcmp(palavras[0], "o") == 0);
    TEST(strcmp(palavras[4], "parque") == 0);
    n = syntax_split_words("Ol\xC3\xA1, mundo!", palavras, 8);
    TEST(n == 2);
    TEST(strcmp(palavras[0], "Ol\xC3\xA1") == 0);
    TEST(syntax_check_phrase("o cachorro corre") == 1);
    TEST(syntax_check_phrase("ola") == 0);
    TEST(syntax_check_phrase("") == 0);
    syntax_build_sentence("o cachorro", "corre", "no parque", frase,
                          sizeof(frase));
    TEST(strcmp(frase, "o cachorro corre no parque") == 0);
    syntax_build_sentence("o gato", "dorme", "", frase, sizeof(frase));
    TEST(strcmp(frase, "o gato dorme") == 0);
}

static void testa_wordgen(void) {
    Lexicon *lex = lexicon_create();
    WordGenerator *wg = NULL;
    char nova[128];
    int ok = 0;

    printf("== gerador de palavras ==\n");
    lexicon_learn_text(lex, "cachorro gato casa bola parque menino boneca");
    wg = wordgen_create(lex);
    TEST(wg != NULL);
    wordgen_collect(wg);
    TEST(wordgen_syllable_count(wg) > 0);
    ok = wordgen_generate(wg, nova, sizeof(nova));
    TEST(ok == 1);
    TEST(nova[0] != '\0');
    TEST(lexicon_contains(lex, nova) == 0); /* palavra nova */
    printf("   palavra gerada: %s\n", nova);
    TEST(wordgen_register(wg, nova) != 0);
    TEST(lexicon_contains(lex, nova) == 1);
    wordgen_destroy(wg);
    lexicon_destroy(lex);
}

static void testa_autoreg(void) {
    Lexicon *lex = lexicon_create();
    AutoReg *ar = autoreg_create(lex);
    char proximas[5][64];
    float probs[5];
    char gerada[256];
    int n = 0;

    printf("== autorregressao ==\n");
    TEST(ar != NULL);
    autoreg_train_text(ar, "eu gosto de estudar eu gosto de ler "
                            "eu gosto de correr eu gosto de estudar");
    TEST(autoreg_pair_count(ar) > 0);
    n = autoreg_predict_next(ar, "gosto", proximas, probs, 5);
    TEST(n == 1);
    TEST(strcmp(proximas[0], "de") == 0);
    TEST(probs[0] > 0.99f);
    n = autoreg_predict_next(ar, "eu", proximas, probs, 5);
    TEST(n == 1);
    TEST(strcmp(proximas[0], "gosto") == 0);
    n = autoreg_predict_next(ar, "de", proximas, probs, 5);
    TEST(n == 3); /* estudar, ler, correr */
    TEST(strcmp(proximas[0], "estudar") == 0); /* mais frequente */
    TEST(probs[0] > probs[1]);
    n = autoreg_predict_next(ar, "inexistente", proximas, probs, 5);
    TEST(n == 0);
    autoreg_generate(ar, "eu", 4, gerada, sizeof(gerada));
    TEST(strcmp(gerada, "eu gosto de estudar") == 0);
    printf("   sequencia gerada: %s\n", gerada);
    autoreg_destroy(ar);
    lexicon_destroy(lex);
}

int main(void) {
    testa_breg();
    testa_charnet();
    testa_lexico();
    testa_morfologia();
    testa_semantica();
    testa_sintaxe();
    testa_wordgen();
    testa_autoreg();
    printf("\nlinguagem: %d passaram, %d falharam\n", passados, falhados);
    return falhados == 0 ? 0 : 1;
}
