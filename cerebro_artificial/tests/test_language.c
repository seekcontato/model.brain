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
#include "language/utf8_util.h"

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
    semnet_learn_sentence(sn, "O ferro N\xC3\x83O \xC3\xA9 metal.");
    TEST(semnet_relation_count(sn) == 1);
    TEST(semnet_find_concept(sn, "ferro") == NULL);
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

static void testa_utf8_truncado(void) {
    static const char truncados[][5] = {
        {(char)0xC3, '\0'},
        {(char)0xE2, '\0'},
        {(char)0xE2, (char)0x82, '\0'},
        {(char)0xF0, '\0'},
        {(char)0xF0, (char)0x9F, '\0'},
        {(char)0xF0, (char)0x9F, (char)0x92, '\0'}
    };
    Lexicon *lex = lexicon_create();
    SemanticNet *sn = semnet_create();
    char palavras[4][64];
    char silabas[4][16];
    char frase[64];
    unsigned int i;

    printf("== UTF-8 incompleto ==\n");
    TEST(lex != NULL);
    TEST(sn != NULL);
    for (i = 0; i < sizeof truncados / sizeof truncados[0]; i++) {
        int consumido = 0;

        (void)breg_encode_char(truncados[i], &consumido);
        TEST(consumido == 1);
        TEST(autoreg_dividir_palavras(truncados[i], palavras, 4) >= 0);
        TEST(syntax_split_words(truncados[i], palavras, 4) >= 0);
        if (lex != NULL) {
            (void)lexicon_add_word(lex, truncados[i]);
        }
        (void)morph_split_syllables(truncados[i], silabas, 4);
        if (sn != NULL) {
            snprintf(frase, sizeof frase, "gato é %s", truncados[i]);
            semnet_learn_sentence(sn, frase);
        }
    }
    lexicon_destroy(lex);
    semnet_destroy(sn);
}

static void testa_utf8_decoder(void) {
    static const struct {
        const char *texto;
        unsigned int primeiro_byte;
    } invalidos[] = {
        {"\xC0\xAF", 0xC0},             /* overlong em 2 bytes */
        {"\xE0\x80\x80", 0xE0},        /* overlong em 3 bytes */
        {"\xED\xA0\x80", 0xED},        /* surrogate UTF-16 */
        {"\xF0\x80\x80\x80", 0xF0},   /* overlong em 4 bytes */
        {"\xF4\x90\x80\x80", 0xF4},   /* acima de U+10FFFF */
        {"\xF5\x80\x80\x80", 0xF5},   /* byte inicial proibido */
        {"\xE2\x28\xA1", 0xE2},        /* continuação inválida */
        {"\x80", 0x80},                 /* continuação isolada */
        {"\xE2", 0xE2},                 /* sequência truncada */
        {"\xE2\x82", 0xE2}              /* sequência truncada */
    };
    unsigned int cp = 0;
    unsigned int i;

    printf("== decodificador UTF-8 estrito ==\n");
    TEST(utf8_decode_cp("A", &cp) == 1 && cp == 0x41);
    TEST(utf8_decode_cp("\xC3\xA1", &cp) == 2 && cp == 0xE1);
    TEST(utf8_decode_cp("\xE2\x82\xAC", &cp) == 3 && cp == 0x20AC);
    TEST(utf8_decode_cp("\xF0\x9F\x98\x80", &cp) == 4 &&
         cp == 0x1F600);
    TEST(utf8_decode_cp(NULL, &cp) == 0);
    TEST(utf8_decode_cp("A", NULL) == 0);
    for (i = 0; i < sizeof invalidos / sizeof invalidos[0]; i++) {
        TEST(utf8_decode_cp(invalidos[i].texto, &cp) == 1);
        TEST(cp == invalidos[i].primeiro_byte);
    }
}

static void testa_casefold_nfc_latin1(void)
{
    static const struct {
        const char *nfc;
        const char *nfd;
    } pares[] = {
        {"\xC3\x80", "A\xCC\x80"}, {"\xC3\x81", "A\xCC\x81"},
        {"\xC3\x82", "A\xCC\x82"}, {"\xC3\x83", "A\xCC\x83"},
        {"\xC3\x84", "A\xCC\x88"}, {"\xC3\x85", "A\xCC\x8A"},
        {"\xC3\x87", "C\xCC\xA7"}, {"\xC3\x88", "E\xCC\x80"},
        {"\xC3\x89", "E\xCC\x81"}, {"\xC3\x8A", "E\xCC\x82"},
        {"\xC3\x8B", "E\xCC\x88"}, {"\xC3\x8C", "I\xCC\x80"},
        {"\xC3\x8D", "I\xCC\x81"}, {"\xC3\x8E", "I\xCC\x82"},
        {"\xC3\x8F", "I\xCC\x88"}, {"\xC3\x91", "N\xCC\x83"},
        {"\xC3\x92", "O\xCC\x80"}, {"\xC3\x93", "O\xCC\x81"},
        {"\xC3\x94", "O\xCC\x82"}, {"\xC3\x95", "O\xCC\x83"},
        {"\xC3\x96", "O\xCC\x88"}, {"\xC3\x99", "U\xCC\x80"},
        {"\xC3\x9A", "U\xCC\x81"}, {"\xC3\x9B", "U\xCC\x82"},
        {"\xC3\x9C", "U\xCC\x88"}, {"\xC3\x9D", "Y\xCC\x81"},
        {"\xC3\xBF", "Y\xCC\x88"}
    };
    char chave[16];
    const char original[] = "E\xCC\x81";
    size_t i;

    printf("== equivalencia canonica Latin-1 limitada ==\n");
    for (i = 0; i < sizeof pares / sizeof pares[0]; i++) {
        TEST(utf8_casecmp(pares[i].nfc, pares[i].nfd) == 0);
        TEST(utf8_casecmp(pares[i].nfd, pares[i].nfc) == 0);
    }
    TEST(utf8_casecmp("\xC3\x89", "E\xCC\x81") == 0);
    TEST(utf8_casefold_copy(original, chave, sizeof chave) ==
         strlen("\xC3\xA9"));
    TEST(strcmp(chave, "\xC3\xA9") == 0);
    TEST(strcmp(original, "E\xCC\x81") == 0);
    TEST(utf8_casecmp("e\xCC\x81", "e\xCC\x82") != 0);
    TEST(utf8_casecmp("a\xCC\x88\xCC\x81",
                      "a\xCC\x81\xCC\x88") != 0);
    TEST(utf8_casecmp("a\xCC\x84", "\xC4\x81") != 0);
}

static void testa_casefold_limites_utf8(void)
{
    enum { LONG_SIZE = 4096 };
    char longo_a[LONG_SIZE + 1];
    char longo_b[LONG_SIZE + 1];
    char original_a[LONG_SIZE + 1];
    char original_b[LONG_SIZE + 1];
    char copia[16];
    char saida[8];
    char invalido[] = {(char)0xFF, '\0'};
    char invalido_original[] = {(char)0xFF, '\0'};
    char truncado2[] = {(char)0xC3, '\0'};
    char truncado2_original[] = {(char)0xC3, '\0'};
    char truncado3[] = {(char)0xE2, (char)0x82, '\0'};
    char truncado3_original[] = {(char)0xE2, (char)0x82, '\0'};
    char truncado4[] = {(char)0xF0, (char)0x9F, (char)0x98, '\0'};
    char truncado4_original[] = {(char)0xF0, (char)0x9F, (char)0x98, '\0'};
    char composto[] = {'E', (char)0xCC, (char)0x81, '\0'};
    char composto_original[] = {'E', (char)0xCC, (char)0x81, '\0'};
    size_t escritos = 99;
    size_t i;

    printf("== limites do casefold UTF-8 ==\n");
    memset(longo_a, 'A', LONG_SIZE);
    memset(longo_b, 'a', LONG_SIZE);
    longo_a[LONG_SIZE] = '\0';
    longo_b[LONG_SIZE] = '\0';
    memcpy(original_a, longo_a, sizeof longo_a);
    memcpy(original_b, longo_b, sizeof longo_b);
    TEST(utf8_casecmp(longo_a, longo_b) == 0);
    TEST(memcmp(longo_a, original_a, sizeof longo_a) == 0);
    TEST(memcmp(longo_b, original_b, sizeof longo_b) == 0);
    longo_b[LONG_SIZE - 1] = 'b';
    memcpy(original_b, longo_b, sizeof longo_b);
    TEST(utf8_casecmp(longo_a, longo_b) != 0);
    TEST(memcmp(longo_a, original_a, sizeof longo_a) == 0);
    TEST(memcmp(longo_b, original_b, sizeof longo_b) == 0);

    TEST(utf8_casecmp(invalido, invalido_original) == 0);
    TEST(utf8_casecmp(invalido, "x") != 0);
    TEST(utf8_casecmp(truncado2, truncado2_original) == 0);
    TEST(utf8_casecmp(truncado3, truncado3_original) == 0);
    TEST(utf8_casecmp(truncado4, truncado4_original) == 0);
    TEST(utf8_casecmp(truncado2, "\xC3\xA9") != 0);
    TEST(utf8_casecmp(truncado3, "\xE2\x82\xAC") != 0);
    TEST(utf8_casecmp(truncado4, "\xF0\x9F\x98\x80") != 0);
    TEST(utf8_casefold_copy_checked(invalido, copia, sizeof copia,
                                    &escritos) == 1);
    TEST(escritos == 1 && memcmp(copia, invalido, 2) == 0);
    TEST(utf8_casefold_copy_checked(truncado3, copia, sizeof copia,
                                    &escritos) == 1);
    TEST(escritos == 2 && memcmp(copia, truncado3, 3) == 0);
    TEST(memcmp(invalido, invalido_original, sizeof invalido) == 0);
    TEST(memcmp(truncado2, truncado2_original, sizeof truncado2) == 0);
    TEST(memcmp(truncado3, truncado3_original, sizeof truncado3) == 0);
    TEST(memcmp(truncado4, truncado4_original, sizeof truncado4) == 0);

    TEST(utf8_casefold_copy_checked("abcd", saida, 5, &escritos) == 1);
    TEST(escritos == 4 && strcmp(saida, "abcd") == 0);
    memset(saida, 'Q', sizeof saida);
    TEST(utf8_casefold_copy_checked("abcd", saida, 4, &escritos) == 0);
    TEST(escritos == 0 && saida[0] == '\0');
    TEST(utf8_casefold_copy_checked("\xC3\xA9", saida, 3,
                                    &escritos) == 1);
    TEST(escritos == 2 && strcmp(saida, "\xC3\xA9") == 0);
    memset(saida, 'Q', sizeof saida);
    TEST(utf8_casefold_copy_checked("\xC3\xA9", saida, 2,
                                    &escritos) == 0);
    TEST(escritos == 0 && saida[0] == '\0');
    TEST(utf8_casefold_copy_checked(composto, saida, 3,
                                    &escritos) == 1);
    TEST(escritos == 2 && strcmp(saida, "\xC3\xA9") == 0);
    memset(saida, 'Q', sizeof saida);
    TEST(utf8_casefold_copy_checked("a\xC3\xA9", saida, 3,
                                    &escritos) == 0);
    TEST(escritos == 0 && saida[0] == '\0');
    TEST(utf8_casefold_copy("a\xC3\xA9", saida, 3) == 0);
    TEST(saida[0] == '\0');
    TEST(memcmp(composto, composto_original, sizeof composto) == 0);

    for (i = 0; i < sizeof saida; i++) {
        saida[i] = 'Q';
    }
    TEST(utf8_casefold_copy_checked(NULL, saida, sizeof saida,
                                    &escritos) == 0);
    TEST(escritos == 0 && saida[0] == '\0');
    saida[0] = 'Q';
    escritos = 99;
    TEST(utf8_casefold_copy_checked("x", saida, 0, &escritos) == 0);
    TEST(escritos == 0 && saida[0] == 'Q');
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
    testa_utf8_truncado();
    testa_utf8_decoder();
    testa_casefold_nfc_latin1();
    testa_casefold_limites_utf8();
    printf("\nlinguagem: %d passaram, %d falharam\n", passados, falhados);
    return falhados == 0 ? 0 : 1;
}
