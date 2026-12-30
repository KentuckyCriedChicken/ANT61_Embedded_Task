#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "error_handler.h"

static unsigned int passed = 0u;
static unsigned int failed = 0u;


#define CHECK(condition)                              \
    do {                                              \
        if (condition) {                              \
            ++passed;                                 \
        } else {                                      \
            ++failed;                                 \
            printf("FAIL line %d: %s\n",              \
                   __LINE__, #condition);             \
        }                                             \
    } while (0)


static void check_definition(
    error_code_t code,
    error_category_t category,
    error_severity_t severity,
    error_action_t action,
    const char *name
)
{
    error_info_t info = error_describe(code);

    CHECK(info.code == code);
    CHECK(info.category == category);
    CHECK(info.severity == severity);
    CHECK(info.action == action);

    const char *actual_name = error_code_name(code);

    CHECK(actual_name != NULL);

    if (actual_name != NULL) {
        CHECK(strcmp(actual_name, name) == 0);
    }
}


#define VERIFY(code, category, severity, action) \
    check_definition(                            \
        code,                                    \
        ERROR_CATEGORY_##category,               \
        ERROR_SEVERITY_##severity,                \
        ERROR_ACTION_##action,                   \
        #code                                    \
    )


static void test_classification(void)
{
    VERIFY(ERR_NONE,
           NONE, INFO, NONE);

    VERIFY(ERR_EXPRESSION_LENGTH,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_EXPRESSION_SYNTAX,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_UNSUPPORTED_OPERATION,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_DIVISION_BY_ZERO,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_MATH_DOMAIN,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_NUMERIC_OVERFLOW,
           APPLICATION, WARNING, RESPOND_ERROR);

    VERIFY(ERR_CRC_MISMATCH,
           COMMUNICATION, WARNING, DISCARD);

    VERIFY(ERR_MALFORMED_PACKET,
           COMMUNICATION, WARNING, DISCARD);

    VERIFY(ERR_UNSUPPORTED_PACKET,
           COMMUNICATION, WARNING, DISCARD);

    VERIFY(ERR_UNEXPECTED_RESPONSE,
           COMMUNICATION, WARNING, DISCARD);

    VERIFY(ERR_COMM_TIMEOUT,
           COMMUNICATION, ERROR, RETRY);

    VERIFY(ERR_RETRY_EXHAUSTED,
           COMMUNICATION, ERROR, ABORT_TRANSACTION);

    VERIFY(ERR_UART_FAILURE,
           SYSTEM, ERROR, ABORT_OPERATION);

    VERIFY(ERR_INVALID_ARGUMENT,
           INTERNAL, ERROR, ABORT_OPERATION);

    VERIFY(ERR_CAPACITY_EXCEEDED,
           INTERNAL, ERROR, ABORT_OPERATION);

    VERIFY(ERR_INVALID_STATE,
           INTERNAL, CRITICAL, ENTER_FAULT_STATE);

    VERIFY(ERR_INTERNAL_FAILURE,
           INTERNAL, CRITICAL, ENTER_FAULT_STATE);

    VERIFY(ERR_INITIALISATION_FAILURE,
           SYSTEM, CRITICAL, ENTER_FAULT_STATE);

    VERIFY(ERR_UNKNOWN,
           INTERNAL, ERROR, ABORT_OPERATION);
}


static void test_parser_translation(void)
{
    CHECK(error_from_parser_status(PARSER_OK)
          == ERR_NONE);

    CHECK(error_from_parser_status(
              PARSER_ERR_NULL_ARGUMENT)
          == ERR_INVALID_ARGUMENT);

    CHECK(error_from_parser_status(PARSER_ERR_LENGTH)
          == ERR_EXPRESSION_LENGTH);

    CHECK(error_from_parser_status(PARSER_ERR_SYNTAX)
          == ERR_EXPRESSION_SYNTAX);

    CHECK(error_from_parser_status(
              PARSER_ERR_UNSUPPORTED)
          == ERR_UNSUPPORTED_OPERATION);

    CHECK(error_from_parser_status(
              PARSER_ERR_DIV_ZERO)
          == ERR_DIVISION_BY_ZERO);

    CHECK(error_from_parser_status(PARSER_ERR_DOMAIN)
          == ERR_MATH_DOMAIN);

    CHECK(error_from_parser_status(
              PARSER_ERR_OVERFLOW)
          == ERR_NUMERIC_OVERFLOW);

    CHECK(error_from_parser_status(
              PARSER_ERR_CAPACITY)
          == ERR_CAPACITY_EXCEEDED);

    CHECK(error_from_parser_status(
              PARSER_ERR_INTERNAL)
          == ERR_INTERNAL_FAILURE);
}


static void test_packet_translation(void)
{
    CHECK(error_from_packet_status(PACKET_OK)
          == ERR_NONE);

    CHECK(error_from_packet_status(
              PACKET_ERR_NULL_ARGUMENT)
          == ERR_INVALID_ARGUMENT);

    CHECK(error_from_packet_status(
              PACKET_ERR_BUFFER_TOO_SMALL)
          == ERR_CAPACITY_EXCEEDED);

    CHECK(error_from_packet_status(
              PACKET_ERR_FRAME_LENGTH)
          == ERR_MALFORMED_PACKET);

    CHECK(error_from_packet_status(PACKET_ERR_COBS)
          == ERR_MALFORMED_PACKET);

    CHECK(error_from_packet_status(PACKET_ERR_CRC)
          == ERR_CRC_MISMATCH);

    CHECK(error_from_packet_status(
              PACKET_ERR_VERSION)
          == ERR_UNSUPPORTED_PACKET);

    CHECK(error_from_packet_status(
              PACKET_ERR_MESSAGE_TYPE)
          == ERR_UNSUPPORTED_PACKET);

    CHECK(error_from_packet_status(
              PACKET_ERR_PAYLOAD_LENGTH)
          == ERR_MALFORMED_PACKET);

    CHECK(error_from_packet_status(
              PACKET_ERR_PAYLOAD_FORMAT)
          == ERR_MALFORMED_PACKET);
}


static void test_unknown_values(void)
{
    const int invalid_codes[] = {
        -1,
        -100,
        INT_MIN,
        ERR_UNKNOWN + 1,
        255,
        1000,
        INT_MAX
    };

    for (size_t i = 0u;
         i < sizeof(invalid_codes) /
             sizeof(invalid_codes[0]);
         ++i) {

        error_code_t code =
            (error_code_t)invalid_codes[i];

        error_info_t info = error_describe(code);

        CHECK(info.code == ERR_UNKNOWN);
        CHECK(info.category == ERROR_CATEGORY_INTERNAL);
        CHECK(info.severity == ERROR_SEVERITY_ERROR);

        CHECK(info.action ==
              ERROR_ACTION_ABORT_OPERATION);

        CHECK(strcmp(error_code_name(code),
                     "ERR_UNKNOWN") == 0);

        CHECK(error_from_parser_status(
                  (parser_status_t)invalid_codes[i])
              == ERR_UNKNOWN);

        CHECK(error_from_packet_status(
                  (packet_status_t)invalid_codes[i])
              == ERR_UNKNOWN);
    }
}


static void test_recovery_invariants(void)
{
    for (int i = ERR_NONE; i <= ERR_UNKNOWN; ++i) {

        error_info_t info =
            error_describe((error_code_t)i);

        /* Application faults must not cause retries. */
        if (info.category == ERROR_CATEGORY_APPLICATION) {
            CHECK(info.action ==
                  ERROR_ACTION_RESPOND_ERROR);
        }

        /* Critical faults must request a fault state. */
        if (info.severity == ERROR_SEVERITY_CRITICAL) {
            CHECK(info.action ==
                  ERROR_ACTION_ENTER_FAULT_STATE);
        }

        /* Only communication timeouts request retries. */
        if (info.action == ERROR_ACTION_RETRY) {
            CHECK(info.code == ERR_COMM_TIMEOUT);
        }
    }

    CHECK(error_describe(ERR_RETRY_EXHAUSTED).action
          == ERROR_ACTION_ABORT_TRANSACTION);

    CHECK(error_describe(ERR_CRC_MISMATCH).action
          == ERROR_ACTION_DISCARD);

    CHECK(error_describe(ERR_NONE).action
          == ERROR_ACTION_NONE);
}


static void test_repeated_calls(void)
{
    for (unsigned int i = 0u; i < 10000u; ++i) {

        error_code_t code =
            (error_code_t)(i % (ERR_UNKNOWN + 1u));

        error_info_t first = error_describe(code);

        /* Interleave another unrelated classification. */
        (void)error_describe(ERR_INTERNAL_FAILURE);

        error_info_t second = error_describe(code);

        CHECK(first.code == second.code);
        CHECK(first.category == second.category);
        CHECK(first.severity == second.severity);
        CHECK(first.action == second.action);

        CHECK(strcmp(error_code_name(code),
                     error_code_name(second.code)) == 0);
    }
}


int main(void)
{
    printf("\nANT61 ERROR HANDLER VERIFICATION\n");

    test_classification();
    test_parser_translation();
    test_packet_translation();
    test_unknown_values();
    test_recovery_invariants();
    test_repeated_calls();

    printf("\nPassed assertions: %u\n", passed);
    printf("Failed assertions: %u\n", failed);

    if (failed != 0u) {
        printf("ERROR HANDLER VERIFICATION FAILED\n");
        return EXIT_FAILURE;
    }

    printf("ALL ERROR HANDLER TESTS PASSED\n");

    return EXIT_SUCCESS;
}