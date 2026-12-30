#include <stdio.h>
#include <string.h>
#include <math.h>

#include "expression_parser.h"

static unsigned int passed = 0u;
static unsigned int failed = 0u;

static void check_valid(
    const char *expression,
    double expected
)
{
    double result = 12345.0;
    parser_error_t error;

    parser_status_t status = evaluate_expression(
        expression,
        strlen(expression),
        &result,
        &error
    );

    double tolerance =
        1e-12 + 1e-12 * fabs(expected);

    if (status == PARSER_OK &&
        error.status == PARSER_OK &&
        error.position == PARSER_NO_POSITION &&
        fabs(result - expected) <= tolerance) {

        ++passed;

        printf(
            "PASS: %s = %.12g\n",
            expression,
            result
        );
    } else {
        ++failed;

        printf(
            "FAIL: %s, status=%d, result=%.12g\n",
            expression,
            (int)status,
            result
        );
    }
}

static void check_invalid(
    const char *expression,
    parser_status_t expected
)
{
    double result = 12345.0;
    parser_error_t error;

    parser_status_t status = evaluate_expression(
        expression,
        strlen(expression),
        &result,
        &error
    );

    if (status == expected &&
        error.status == expected &&
        result == 12345.0) {

        ++passed;

        printf(
            "PASS: %s rejected, status=%d\n",
            expression,
            (int)status
        );
    } else {
        ++failed;

        printf(
            "FAIL: %s, status=%d, result=%.12g\n",
            expression,
            (int)status,
            result
        );
    }
}

void app_main(void)
{
    printf("\nANT61 PARSER TARGET VERIFICATION\n");
    printf("sizeof(double): %zu bytes\n", sizeof(double));
    printf("sizeof(size_t): %zu bytes\n", sizeof(size_t));

    check_valid("-sqrt(2+4.25*8)", -6.0);
    check_valid("2+3*4", 14.0);
    check_valid("(2+3)*4", 20.0);
    check_valid("8-3-2", 3.0);
    check_valid("12/3/2", 2.0);
    check_valid("sqrt(sqrt(81))", 3.0);
    check_valid("2*-3", -6.0);
    check_valid(".5+1.25", 1.75);

    check_invalid("1/0", PARSER_ERR_DIV_ZERO);
    check_invalid("sqrt(-4)", PARSER_ERR_DOMAIN);
    check_invalid("sqrt()", PARSER_ERR_SYNTAX);
    check_invalid("2+", PARSER_ERR_SYNTAX);

    /* Recovery after invalid expressions. */
    check_valid("sqrt(144)+2", 14.0);

    printf(
        "\nPassed: %u | Failed: %u\n",
        passed,
        failed
    );

    if (failed == 0u) {
        printf("ALL TARGET CHECKS PASSED.\n");
    } else {
        printf("TARGET VERIFICATION FAILED.\n");
    }
}