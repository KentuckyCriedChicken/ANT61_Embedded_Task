/* Step 3.2.3D/E: directed converter tests and Python reference bridge.
 * No production code is changed. The original ten tests remain separate. */
#include "parser_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define MAX PARSER_MAX_TOKENS
static const char *test_name;
static unsigned passed;

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL: %s line %d: %s\n", test_name, __LINE__, #x); \
    exit(EXIT_FAILURE); } } while (0)

static void pass(void)
{
    ++passed;
    printf("PASS: %s\n", test_name);
}

/* Fixture notation: P/N=unary +/-; S=sqrt (four source bytes).
 * Each digit is a separate number token, even in malformed fixtures. */
static size_t fixture(const char *s, token_t *tokens, size_t *length)
{
    size_t n = 0u, pos = 0u;
    for (; *s != '\0'; ++s) {
        token_t t = {0};
        CHECK(n < MAX);
        t.position = (uint16_t)pos;
        ++pos;
        switch (*s) {
        case '+': t.type = TOKEN_ADD; break;
        case '-': t.type = TOKEN_SUBTRACT; break;
        case '*': t.type = TOKEN_MULTIPLY; break;
        case '/': t.type = TOKEN_DIVIDE; break;
        case 'P': t.type = TOKEN_UNARY_PLUS; break;
        case 'N': t.type = TOKEN_UNARY_MINUS; break;
        case 'S': t.type = TOKEN_SQRT; pos += 3u; break;
        case '(': t.type = TOKEN_LEFT_PAREN; break;
        case ')': t.type = TOKEN_RIGHT_PAREN; break;
        default:
            CHECK(*s >= '0' && *s <= '9');
            t.type = TOKEN_NUMBER;
            t.value = (double)(*s - '0');
            break;
        }
        tokens[n++] = t;
    }
    *length = pos;
    return n;
}

static void guard(const void *p, size_t bytes)
{
    const unsigned char *b = p;
    for (size_t i = 0; i < bytes; ++i) CHECK(b[i] == 0xA5u);
}

/* expected points to an independently specified postfix sequence.
 * Error cases require zero published count, but scratch may be modified. */
static void check_case(const token_t *in, size_t n, size_t len,
                       const token_t *expected, size_t expected_n,
                       size_t out_cap, size_t stack_cap,
                       parser_status_t want, size_t want_pos)
{
    token_t out[MAX + 2u];
    uint32_t stack[PARSER_MAX_OPERATORS + 2u];
    unsigned char saved[sizeof(token_t) * (MAX + 1u)];
    size_t out_n = SIZE_MAX;
    parser_error_t error = {PARSER_ERR_INTERNAL, 0u};
    CHECK(n <= MAX + 1u);
    CHECK(out_cap <= MAX && stack_cap <= PARSER_MAX_OPERATORS);
    if (n != 0u) memcpy(saved, in, n * sizeof(*in));
    memset(out, 0xA5, sizeof(out));
    memset(stack, 0xA5, sizeof(stack));

    parser_status_t got = parser_to_postfix(
        in, n, len, out + 1u, out_cap, &out_n,
        stack + 1u, stack_cap, &error);

    if (got != want || error.position != want_pos) {
        fprintf(stderr, "%s: got status=%d pos=%zu; expected status=%d pos=%zu\n",
                test_name, (int)got, error.position, (int)want, want_pos);
    }
    CHECK(got == want);
    CHECK(error.status == want);
    CHECK(error.position == want_pos);
    CHECK(out_n == (want == PARSER_OK ? expected_n : 0u));
    if (want == PARSER_OK) {
        for (size_t i = 0; i < expected_n; ++i) {
            CHECK(out[i + 1u].type == expected[i].type);
            CHECK(out[i + 1u].position == expected[i].position);
            if (expected[i].type == TOKEN_NUMBER)
                CHECK(out[i + 1u].value == expected[i].value);
        }
    }
    if (n != 0u) CHECK(memcmp(saved, in, n * sizeof(*in)) == 0);
    guard(out, sizeof(out[0]));
    guard(out + 1u + out_cap, (MAX + 1u - out_cap) * sizeof(out[0]));
    guard(stack, sizeof(stack[0]));
    guard(stack + 1u + stack_cap,
          (PARSER_MAX_OPERATORS + 1u - stack_cap) * sizeof(stack[0]));
    pass();
}

/* Order explicitly lists original token indices in the correct postfix order.
 * This checks associativity even when two equal operators appear. */
static void conversion(const char *name, const char *expr, const char *order)
{
    token_t in[MAX], expected[MAX];
    size_t len, n, k = strlen(order);
    test_name = name;
    n = fixture(expr, in, &len);
    CHECK(k <= MAX);
    for (size_t i = 0; i < k; ++i) {
        CHECK(order[i] >= '0' && order[i] <= '9');
        size_t j = (size_t)(order[i] - '0');
        CHECK(j < n);
        expected[i] = in[j];
    }
    check_case(in, n, len, expected, k, MAX, PARSER_MAX_OPERATORS,
               PARSER_OK, PARSER_NO_POSITION);
}

static void test_order(void)
{
    const struct { const char *name, *expr, *order; } cases[] = {
        {"prec 2+3*4", "2+3*4", "02431"},
        {"prec 2*3+4", "2*3+4", "02143"},
        {"left subtraction", "8-3-2", "02143"},
        {"left division", "8/4/2", "02143"},
        {"division then multiply", "8/2*3", "02143"},
        {"multiply then division", "8*2/4", "02143"},
        {"subtract then add", "8-2+3", "02143"},
        {"add then subtract", "8+2-3", "02143"},
        {"subtraction vs division", "8-4/2", "02431"},
        {"division vs subtraction", "8/4-2", "02143"},
        {"double unary minus", "NN5", "210"},
        {"mixed three unary", "NPN5", "3210"},
        {"multiply unary minus", "2*N3", "0321"},
        {"unary before multiply", "N2*3", "1032"},
        {"subtract unary minus", "2-N3", "0321"},
        {"add unary plus", "2+P3", "0321"},
        {"unary both sides of division", "P2/N3", "10432"},
        {"unary both sides of addition", "N2+N3", "10432"},
        {"parenthesized addition", "(2+3)*4", "13265"},
        {"parentheses right operand", "2*(3+4)", "03541"},
        {"nested parentheses", "((5))", "2"},
        {"unary applied to group", "N(2+3)", "2430"},
        {"sqrt then addition", "S(9)+2", "2054"},
        {"multiply by sqrt", "2*S(9)", "0421"},
        {"nested sqrt", "S(S(9))", "420"},
        {"sqrt contains addition and sqrt", "S(4+S(9))", "26430"},
        {"unary applied to sqrt", "NS(9)", "310"},
        {"sqrt of negative is structurally valid", "S(N4)", "320"},
        {"division by zero is structurally valid", "5/0", "021"},
        {"function inside group with unary", "N(S(4)+2)", "42760"}
    };
    for (size_t i = 0; i < COUNT(cases); ++i) {
        conversion(cases[i].name, cases[i].expr, cases[i].order);
    }
}

static void test_errors(void)
{
    const struct { const char *name, *expr; size_t position; } cases[] = {
        {"empty group", "()", 1u},
        {"unmatched closing", ")", 0u},
        {"unmatched opening", "(2+3", 0u},
        {"extra closing", "2+3)", 3u},
        {"empty sqrt", "S()", 5u},
        {"opening only", "(", 1u},
        {"trailing binary operator", "2+", 2u},
        {"leading binary operator", "*2", 0u},
        {"adjacent binary operators", "2+*3", 2u},
        {"adjacent numbers", "23", 1u},
        {"implicit multiply", "2(3)", 1u},
        {"sqrt missing opening", "S2", 4u}
    };
    for (size_t i = 0; i < COUNT(cases); ++i) {
        token_t in[MAX];
        size_t len;
        test_name = cases[i].name;
        size_t n = fixture(cases[i].expr, in, &len);
        check_case(in, n, len, NULL, 0u, MAX, PARSER_MAX_OPERATORS,
                   PARSER_ERR_SYNTAX, cases[i].position);
    }
}

static void test_bounds(void)
{
    token_t in[MAX + 1u] = {0}, expected[MAX] = {0};
    size_t len, n;

    test_name = "maximum 128 tokens: 127 unary operators";
    for (size_t i = 0; i < MAX; ++i) {
        in[i].position = (uint16_t)i;
        in[i].type = i == MAX - 1u ? TOKEN_NUMBER : TOKEN_UNARY_MINUS;
        in[i].value = i == MAX - 1u ? 5.0 : 0.0;
    }
    for (size_t i = 0; i < MAX; ++i) expected[i] = in[MAX - 1u - i];
    check_case(in, MAX, MAX, expected, MAX, MAX, MAX,
               PARSER_OK, PARSER_NO_POSITION);

    test_name = "maximum binary chain (127 tokens)";
    for (size_t i = 0; i < 127u; ++i) {
        in[i].position = (uint16_t)i;
        in[i].type = i % 2u == 0u ? TOKEN_NUMBER : TOKEN_ADD;
        in[i].value = (double)(i / 2u);
    }
    expected[0] = in[0];
    for (size_t i = 1u; i < 64u; ++i) {
        expected[2u*i - 1u] = in[2u*i];
        expected[2u*i] = in[2u*i - 1u];
    }
    check_case(in, 127u, 127u, expected, 127u, MAX, MAX,
               PARSER_OK, PARSER_NO_POSITION);

    test_name = "exact output and operator capacities";
    n = fixture("2+3", in, &len);
    expected[0] = in[0]; expected[1] = in[2]; expected[2] = in[1];
    check_case(in, n, len, expected, 3u, 3u, 1u, PARSER_OK, PARSER_NO_POSITION);

    test_name = "one short output buffer";
    check_case(in, n, len, NULL, 0u, 2u, 1u, PARSER_ERR_CAPACITY, 1u);

    test_name = "zero operator capacity";
    check_case(in, n, len, NULL, 0u, 3u, 0u, PARSER_ERR_CAPACITY, 1u);

    test_name = "zero output capacity";
    check_case(in, n, len, NULL, 0u, 0u, 1u, PARSER_ERR_CAPACITY, 0u);

    test_name = "operator stack one short";
    n = fixture("NN5", in, &len);
    check_case(in, n, len, NULL, 0u, MAX, 1u, PARSER_ERR_CAPACITY, 1u);

    test_name = "zero expression length";
    n = fixture("5", in, &len);
    check_case(in, n, 0u, NULL, 0u, MAX, MAX, PARSER_ERR_LENGTH, PARSER_NO_POSITION);

    test_name = "expression length over 128";
    check_case(in, n, MAX + 1u, NULL, 0u, MAX, MAX, PARSER_ERR_LENGTH, PARSER_NO_POSITION);

    test_name = "zero tokens (whitespace only)";
    check_case(in, 0u, 1u, NULL, 0u, MAX, MAX, PARSER_ERR_SYNTAX, 1u);

    test_name = "token count over maximum";
    check_case(in, MAX + 1u, MAX, NULL, 0u, MAX, MAX,
               PARSER_ERR_CAPACITY, PARSER_NO_POSITION);

    test_name = "token count exceeds expression length";
    n = fixture("23", in, &len);
    check_case(in, n, 1u, NULL, 0u, MAX, MAX, PARSER_ERR_SYNTAX, PARSER_NO_POSITION);

    test_name = "position outside expression";
    n = fixture("5", in, &len);
    in[0].position = 1u;
    check_case(in, n, len, NULL, 0u, MAX, MAX, PARSER_ERR_SYNTAX, PARSER_NO_POSITION);

    test_name = "unsupported token enum";
    in[0].position = 0u;
    in[0].type = (token_type_t)99;
    check_case(in, n, len, NULL, 0u, MAX, MAX, PARSER_ERR_UNSUPPORTED, 0u);

    test_name = "maximum source length with trailing whitespace";
    n = fixture("5", in, &len);
    expected[0] = in[0];
    check_case(in, n, MAX, expected, 1u, MAX, MAX, PARSER_OK, PARSER_NO_POSITION);
}

static void test_interface_and_recovery(void)
{
    token_t in[MAX], out[MAX];
    uint32_t stack[MAX];
    parser_error_t err;
    size_t n, len, out_n;
    n = fixture("5", in, &len);

    test_name = "NULL input";
    out_n = SIZE_MAX;
    CHECK(parser_to_postfix(NULL, n, len, out, MAX, &out_n, stack, MAX, &err)
          == PARSER_ERR_NULL_ARGUMENT);
    CHECK(out_n == 0u && err.status == PARSER_ERR_NULL_ARGUMENT);
    pass();

    test_name = "NULL output";
    out_n = SIZE_MAX;
    CHECK(parser_to_postfix(in, n, len, NULL, MAX, &out_n, stack, MAX, &err)
          == PARSER_ERR_NULL_ARGUMENT);
    CHECK(out_n == 0u && err.status == PARSER_ERR_NULL_ARGUMENT);
    pass();

    test_name = "NULL output count";
    CHECK(parser_to_postfix(in, n, len, out, MAX, NULL, stack, MAX, &err)
          == PARSER_ERR_NULL_ARGUMENT);
    CHECK(err.status == PARSER_ERR_NULL_ARGUMENT);
    pass();

    test_name = "NULL operator stack";
    out_n = SIZE_MAX;
    CHECK(parser_to_postfix(in, n, len, out, MAX, &out_n, NULL, MAX, &err)
          == PARSER_ERR_NULL_ARGUMENT);
    CHECK(out_n == 0u && err.status == PARSER_ERR_NULL_ARGUMENT);
    pass();

    test_name = "optional NULL error pointer";
    CHECK(parser_to_postfix(in, n, len, out, MAX, &out_n, stack, MAX, NULL)
          == PARSER_OK);
    CHECK(out_n == 1u && out[0].value == 5.0);
    pass();

    test_name = "valid-invalid-valid with reused scratch";
    n = fixture("2+3", in, &len);
    CHECK(parser_to_postfix(in, n, len, out, MAX, &out_n, stack, MAX, &err)
          == PARSER_OK);
    CHECK(out_n == 3u && out[2].type == TOKEN_ADD);
    n = fixture("(2+3", in, &len);
    CHECK(parser_to_postfix(in, n, len, out, MAX, &out_n, stack, MAX, &err)
          == PARSER_ERR_SYNTAX);
    CHECK(out_n == 0u);
    n = fixture("S(9)", in, &len);
    CHECK(parser_to_postfix(in, n, len, out, MAX, &out_n, stack, MAX, &err)
          == PARSER_OK);
    CHECK(out_n == 2u && out[0].type == TOKEN_NUMBER && out[0].value == 9.0);
    CHECK(out[1].type == TOKEN_SQRT && err.status == PARSER_OK);
    CHECK(err.position == PARSER_NO_POSITION);
    pass();
}

/* CLI for independent Python comparisons: source -> real tokenizer -> real
 * converter. Directed tests above never call the tokenizer. */
static int bridge(const char *expr)
{
    token_t in[MAX], out[MAX];
    uint32_t stack[MAX];
    size_t n = 0u, out_n = 0u, len = strlen(expr);
    parser_error_t err;
    parser_status_t status = parser_tokenize(expr, len, in, MAX, &n, &err);
    if (status == PARSER_OK)
        status = parser_to_postfix(in, n, len, out, MAX, &out_n, stack, MAX, &err);
    if (status != PARSER_OK) {
        fprintf(stderr, "Expression rejected (status=%d, position=%zu): %s\n",
                (int)status, err.position, expr);
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < out_n; ++i) {
        printf("%d %u %.17g\n", (int)out[i].type,
               (unsigned int)out[i].position,
               out[i].type == TOKEN_NUMBER ? out[i].value : 0.0);
    }
    return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--postfix") == 0) return bridge(argv[2]);
    if (argc != 1) return EXIT_FAILURE;
    test_order();
    test_errors();
    test_bounds();
    test_interface_and_recovery();
    printf("%u extended directed tests passed\n", passed);
    return EXIT_SUCCESS;
}
