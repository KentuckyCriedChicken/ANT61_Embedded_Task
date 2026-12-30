#include "parser_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define ARRAY_COUNT(a) \
    (sizeof(a) / sizeof((a)[0]))

#define NUM(v, p) \
    { .value = (v), \
      .type = TOKEN_NUMBER, \
      .position = (p) }

#define TOK(t, p) \
    { .value = 0.0, \
      .type = (t), \
      .position = (p) }

static const char *current_test;
static unsigned int tests_passed = 0u;

#define CHECK(condition)                         \
    do {                                         \
        if (!(condition)) {                      \
            fprintf(stderr,                     \
                    "FAIL: %s at line %d: %s\n",  \
                    current_test,                \
                    __LINE__,                    \
                    #condition);                 \
            exit(EXIT_FAILURE);                  \
        }                                        \
    } while (0)


static void check_conversion(
    const char *name,
    const token_t *infix,
    size_t infix_count,
    size_t expression_length,
    const token_t *expected,
    size_t expected_count)
{
    current_test = name;

    token_t postfix[PARSER_MAX_TOKENS];

    uint32_t operator_stack[PARSER_MAX_OPERATORS];

    size_t postfix_count = SIZE_MAX;

    parser_error_t error;

    parser_status_t status = parser_to_postfix(
        infix,
        infix_count,
        expression_length,
        postfix,
        PARSER_MAX_TOKENS,
        &postfix_count,
        operator_stack,
        PARSER_MAX_OPERATORS,
        &error);

    CHECK(status == PARSER_OK);

    CHECK(error.status == PARSER_OK);

    CHECK(error.position == PARSER_NO_POSITION);

    CHECK(postfix_count == expected_count);

    for (size_t i = 0u; i < expected_count; ++i) {

        CHECK(postfix[i].type ==
              expected[i].type);

        CHECK(postfix[i].position ==
              expected[i].position);

        if (expected[i].type == TOKEN_NUMBER) {

            CHECK(postfix[i].value ==
                  expected[i].value);
        }
    }

    ++tests_passed;

    printf("PASS: %s\n", name);
}

static void test_basic_conversion(void)
{
    /* SY-001: Single integer */

    {
        const token_t infix[] = {
            NUM(42.0, 0)
        };

        const token_t expected[] = {
            NUM(42.0, 0)
        };

        check_conversion(
            "SY-001 single integer",
            infix, ARRAY_COUNT(infix), 2u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-002: Single decimal */

    {
        const token_t infix[] = {
            NUM(4.25, 0)
        };

        const token_t expected[] = {
            NUM(4.25, 0)
        };

        check_conversion(
            "SY-002 single decimal",
            infix, ARRAY_COUNT(infix), 4u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-003: Addition */

    {
        const token_t infix[] = {
            NUM(2.0, 0),
            TOK(TOKEN_ADD, 1),
            NUM(3.0, 2)
        };

        const token_t expected[] = {
            NUM(2.0, 0),
            NUM(3.0, 2),
            TOK(TOKEN_ADD, 1)
        };

        check_conversion(
            "SY-003 addition",
            infix, ARRAY_COUNT(infix), 3u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-004: Subtraction */

    {
        const token_t infix[] = {
            NUM(8.0, 0),
            TOK(TOKEN_SUBTRACT, 1),
            NUM(3.0, 2)
        };

        const token_t expected[] = {
            NUM(8.0, 0),
            NUM(3.0, 2),
            TOK(TOKEN_SUBTRACT, 1)
        };

        check_conversion(
            "SY-004 subtraction",
            infix, ARRAY_COUNT(infix), 3u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-005: Multiplication */

    {
        const token_t infix[] = {
            NUM(4.0, 0),
            TOK(TOKEN_MULTIPLY, 1),
            NUM(5.0, 2)
        };

        const token_t expected[] = {
            NUM(4.0, 0),
            NUM(5.0, 2),
            TOK(TOKEN_MULTIPLY, 1)
        };

        check_conversion(
            "SY-005 multiplication",
            infix, ARRAY_COUNT(infix), 3u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-006: Division */

    {
        const token_t infix[] = {
            NUM(8.0, 0),
            TOK(TOKEN_DIVIDE, 1),
            NUM(2.0, 2)
        };

        const token_t expected[] = {
            NUM(8.0, 0),
            NUM(2.0, 2),
            TOK(TOKEN_DIVIDE, 1)
        };

        check_conversion(
            "SY-006 division",
            infix, ARRAY_COUNT(infix), 3u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-007: Unary positive */

    {
        const token_t infix[] = {
            TOK(TOKEN_UNARY_PLUS, 0),
            NUM(5.0, 1)
        };

        const token_t expected[] = {
            NUM(5.0, 1),
            TOK(TOKEN_UNARY_PLUS, 0)
        };

        check_conversion(
            "SY-007 unary positive",
            infix, ARRAY_COUNT(infix), 2u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-008: Unary negative */

    {
        const token_t infix[] = {
            TOK(TOKEN_UNARY_MINUS, 0),
            NUM(5.0, 1)
        };

        const token_t expected[] = {
            NUM(5.0, 1),
            TOK(TOKEN_UNARY_MINUS, 0)
        };

        check_conversion(
            "SY-008 unary negative",
            infix, ARRAY_COUNT(infix), 2u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-009: Simple parentheses */

    {
        const token_t infix[] = {
            TOK(TOKEN_LEFT_PAREN, 0),
            NUM(5.0, 1),
            TOK(TOKEN_RIGHT_PAREN, 2)
        };

        const token_t expected[] = {
            NUM(5.0, 1)
        };

        check_conversion(
            "SY-009 simple parentheses",
            infix, ARRAY_COUNT(infix), 3u,
            expected, ARRAY_COUNT(expected));
    }

    /* SY-010: Simple square root */

    {
        const token_t infix[] = {
            TOK(TOKEN_SQRT, 0),
            TOK(TOKEN_LEFT_PAREN, 4),
            NUM(9.0, 5),
            TOK(TOKEN_RIGHT_PAREN, 6)
        };

        const token_t expected[] = {
            NUM(9.0, 5),
            TOK(TOKEN_SQRT, 0)
        };

        check_conversion(
            "SY-010 simple square root",
            infix, ARRAY_COUNT(infix), 7u,
            expected, ARRAY_COUNT(expected));
    }
}


int main(void)
{
    printf("Shunting Yard independent unit tests\n");
    printf("-----------------------------------\n");

    test_basic_conversion();

    printf("-----------------------------------\n");

    printf("%u directed tests passed\n",
           tests_passed);

    return EXIT_SUCCESS;
}
