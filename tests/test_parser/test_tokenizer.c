#include "parser_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *current;
static unsigned cases;

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s line %d: %s\n", current, __LINE__, #expr); exit(1); \
} } while (0)

static void begin(const char *name)
{
    current = name;
    ++cases;
}

static const struct {
    const char *name, *input;
    size_t count;
    token_t expected[10];
} good[] = {
    {"integer", "42", 1, {{42, TOKEN_NUMBER, 0}}},
    {"all binary", "1+2-3*4/5", 9, {{1, TOKEN_NUMBER, 0}, {0, TOKEN_ADD, 1}, {2, TOKEN_NUMBER, 2}, {0, TOKEN_SUBTRACT, 3}, {3, TOKEN_NUMBER, 4}, {0, TOKEN_MULTIPLY, 5}, {4, TOKEN_NUMBER, 6}, {0, TOKEN_DIVIDE, 7}, {5, TOKEN_NUMBER, 8}}},
    {"ANT61", "-sqrt(2+4.25*8)", 9, {{0, TOKEN_UNARY_MINUS, 0}, {0, TOKEN_SQRT, 1}, {0, TOKEN_LEFT_PAREN, 5}, {2, TOKEN_NUMBER, 6}, {0, TOKEN_ADD, 7}, {4.25, TOKEN_NUMBER, 8}, {0, TOKEN_MULTIPLY, 12}, {8, TOKEN_NUMBER, 13}, {0, TOKEN_RIGHT_PAREN, 14}}},
    {"unary chain", "+-+2", 4, {{0, TOKEN_UNARY_PLUS, 0}, {0, TOKEN_UNARY_MINUS, 1}, {0, TOKEN_UNARY_PLUS, 2}, {2, TOKEN_NUMBER, 3}}},
    {"binary unary", "1--2", 4, {{1, TOKEN_NUMBER, 0}, {0, TOKEN_SUBTRACT, 1}, {0, TOKEN_UNARY_MINUS, 2}, {2, TOKEN_NUMBER, 3}}},
    {"leading zeros", "0003", 1, {{3, TOKEN_NUMBER, 0}}},
    {"leading point", ".5", 1, {{0.5, TOKEN_NUMBER, 0}}},
    {"trailing point", "5.", 1, {{5, TOKEN_NUMBER, 0}}},
    {"fraction", "0.125", 1, {{0.125, TOKEN_NUMBER, 0}}},
    {"permitted whitespace", " \t2\r+\n3 ", 3, {{2, TOKEN_NUMBER, 2}, {0, TOKEN_ADD, 4}, {3, TOKEN_NUMBER, 6}}},
    {"sqrt whitespace", "sqrt \t(9)", 4, {{0, TOKEN_SQRT, 0}, {0, TOKEN_LEFT_PAREN, 6}, {9, TOKEN_NUMBER, 7}, {0, TOKEN_RIGHT_PAREN, 8}}},
    {"empty group", "()", 2, {{0, TOKEN_LEFT_PAREN, 0}, {0, TOKEN_RIGHT_PAREN, 1}}},
    {"sqrt empty", "sqrt()", 3, {{0, TOKEN_SQRT, 0}, {0, TOKEN_LEFT_PAREN, 4}, {0, TOKEN_RIGHT_PAREN, 5}}},
    {"open only", "(", 1, {{0, TOKEN_LEFT_PAREN, 0}}},
    {"extra close", "1))", 3, {{1, TOKEN_NUMBER, 0}, {0, TOKEN_RIGHT_PAREN, 1}, {0, TOKEN_RIGHT_PAREN, 2}}},
    {"missing close", "(2", 2, {{0, TOKEN_LEFT_PAREN, 0}, {2, TOKEN_NUMBER, 1}}},
    {"division zero", "5/0", 3, {{5, TOKEN_NUMBER, 0}, {0, TOKEN_DIVIDE, 1}, {0, TOKEN_NUMBER, 2}}},
    {"negative root", "sqrt(-4)", 5, {{0, TOKEN_SQRT, 0}, {0, TOKEN_LEFT_PAREN, 4}, {0, TOKEN_UNARY_MINUS, 5}, {4, TOKEN_NUMBER, 6}, {0, TOKEN_RIGHT_PAREN, 7}}},
};

static const struct {
    const char *name, *input;
    parser_status_t status;
    size_t position;
} bad[] = {
    {"zero length", "", PARSER_ERR_LENGTH, PARSER_NO_POSITION},
    {"spaces", " \t", PARSER_ERR_SYNTAX, 2},
    {"dot", ".", PARSER_ERR_SYNTAX, 0},
    {"second point", "1.2.3", PARSER_ERR_SYNTAX, 3},
    {"consecutive dots", "1..2", PARSER_ERR_SYNTAX, 2},
    {"scientific", "1e2", PARSER_ERR_UNSUPPORTED, 1},
    {"capital exponent", "1E-2", PARSER_ERR_UNSUPPORTED, 1},
    {"power", "2^3", PARSER_ERR_UNSUPPORTED, 1},
    {"other function", "sin(5)", PARSER_ERR_UNSUPPORTED, 0},
    {"truncated sqrt", "sqr", PARSER_ERR_UNSUPPORTED, 0},
    {"single s", "s", PARSER_ERR_UNSUPPORTED, 0},
    {"uppercase", "SQRT(4)", PARSER_ERR_UNSUPPORTED, 0},
    {"sqrt no paren", "sqrt 4", PARSER_ERR_SYNTAX, 5},
    {"bare sqrt", "sqrt", PARSER_ERR_SYNTAX, 4},
    {"split name", "sq rt(4)", PARSER_ERR_UNSUPPORTED, 0},
    {"adjacent numbers", "1 2", PARSER_ERR_SYNTAX, 2},
    {"implicit multiply", "2(3)", PARSER_ERR_SYNTAX, 1},
    {"adjacent groups", "(2)(3)", PARSER_ERR_SYNTAX, 3},
    {"group number", "(2)3", PARSER_ERR_SYNTAX, 3},
    {"adjacent function", "2sqrt(9)", PARSER_ERR_SYNTAX, 1},
    {"split fraction", "1 .2", PARSER_ERR_SYNTAX, 2},
    {"binary placement", "1+/2", PARSER_ERR_SYNTAX, 2},
    {"leading multiply", "*1", PARSER_ERR_SYNTAX, 0},
    {"trailing operator", "1+ ", PARSER_ERR_SYNTAX, 3},
    {"operator before close", "(2*)", PARSER_ERR_SYNTAX, 3},
    {"bare unary", "-", PARSER_ERR_SYNTAX, 1},
    {"vertical tab", "1\v2", PARSER_ERR_UNSUPPORTED, 1},
    {"form feed", "1\f2", PARSER_ERR_UNSUPPORTED, 1},
};

static token_t storage[PARSER_MAX_TOKENS + 1];
static size_t count;
static parser_error_t error;

static void failure(const char *name, const char *input, size_t length, size_t cap,
                    parser_status_t status, size_t position)
{
    begin(name);
    count = SIZE_MAX;
    memset(storage, 0xA5, sizeof storage);
    unsigned char guard[sizeof(token_t)];
    memcpy(guard, &storage[cap], sizeof guard);
    CHECK(parser_tokenize(input, length, storage, cap, &count, &error) == status);
    CHECK(error.status == status && error.position == position && count == 0);
    CHECK(memcmp(guard, &storage[cap], sizeof guard) == 0);
}

static void directed(void)
{
    for (size_t i = 0; i < sizeof good / sizeof good[0]; ++i) {
        begin(good[i].name);
        CHECK(parser_tokenize(good[i].input, strlen(good[i].input), storage,
                              good[i].count, &count, &error) == PARSER_OK);
        CHECK(count == good[i].count && error.status == PARSER_OK &&
              error.position == PARSER_NO_POSITION);
        for (size_t j = 0; j < count; ++j) {
            CHECK(storage[j].type == good[i].expected[j].type);
            CHECK(storage[j].position == good[i].expected[j].position);
            if (storage[j].type == TOKEN_NUMBER)
                CHECK(storage[j].value == good[i].expected[j].value);
        }
    }
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        failure(bad[i].name, bad[i].input, strlen(bad[i].input), 128, bad[i].status, bad[i].position);

    char bytes[128];
    memset(bytes, '-', sizeof bytes);
    bytes[127] = '1';
    begin("128 nonterminated tokens exact fit");
    CHECK(parser_tokenize(bytes, sizeof bytes, storage, 128, &count, NULL) == PARSER_OK);
    CHECK(count == 128 && storage[127].type == TOKEN_NUMBER && storage[127].value == 1);
    for (size_t i = 0; i < count; ++i)
        CHECK(storage[i].position == i && (i == 127 || storage[i].type == TOKEN_UNARY_MINUS));
    failure("one token short", bytes, 128, 127, PARSER_ERR_CAPACITY, 127);
    memset(bytes, '9', sizeof bytes);
    begin("128 digit nonterminated literal");
    CHECK(parser_tokenize(bytes, 128, storage, 1, &count, NULL) == PARSER_OK);
    CHECK(count == 1 && storage[0].value > 9e127 && storage[0].value < 1.01e128);
    failure("oversized", bytes, 129, 1, PARSER_ERR_LENGTH, PARSER_NO_POSITION);
    failure("zero capacity", "1", 1, 0, PARSER_ERR_CAPACITY, 0);
    failure("partial decimal output", "2+3", 3, 2, PARSER_ERR_CAPACITY, 2);
    failure("embedded null", "1\0x", 3, 3, PARSER_ERR_UNSUPPORTED, 1);
    failure("non ASCII", "\xff", 1, 1, PARSER_ERR_UNSUPPORTED, 0);
    failure("null input", NULL, 1, 1, PARSER_ERR_NULL_ARGUMENT, PARSER_NO_POSITION);
    begin("null storage");
    count = 1;
    CHECK(parser_tokenize("1", 1, NULL, 1, &count, &error) == PARSER_ERR_NULL_ARGUMENT);
    CHECK(count == 0 && error.position == PARSER_NO_POSITION);
    begin("null count");
    CHECK(parser_tokenize("1", 1, storage, 1, NULL, &error) == PARSER_ERR_NULL_ARGUMENT);
    CHECK(error.status == PARSER_ERR_NULL_ARGUMENT && error.position == PARSER_NO_POSITION);
    begin("valid invalid valid recovery without error storage");
    CHECK(parser_tokenize("1", 1, storage, 1, &count, NULL) == PARSER_OK && count == 1);
    CHECK(parser_tokenize("1+", 2, storage, 2, &count, NULL) == PARSER_ERR_SYNTAX && count == 0);
    CHECK(parser_tokenize(".5", 2, storage, 1, &count, NULL) == PARSER_OK);
    CHECK(count == 1 && storage[0].value == 0.5);
    printf("%u named directed tests passed\n", cases);
}

int main(int argc, char **argv)
{
    if (argc == 1) {
        directed();
        return 0;
    }
    if (argc != 3 || strcmp(argv[1], "--number") != 0) return 2;
    size_t length = strlen(argv[2]);
    parser_status_t status = parser_tokenize(argv[2], length, storage, 128, &count, &error);
    if (status != PARSER_OK || count != 1 || storage[0].type != TOKEN_NUMBER ||
        strspn(argv[2], "0123456789.") != length) {
        fprintf(stderr, "Invalid unsigned literal (tokenizer status %d, position %zu)\n",
                (int)status, error.position);
        return 1;
    }
    printf("%.17g\n", storage[0].value);
    return 0;
}
