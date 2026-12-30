#include <stdio.h>
#include <string.h>

#include "error_handler.h"

static unsigned int passed = 0u;
static unsigned int failed = 0u;


static void check(int condition, const char *name)
{
    if (condition) {
        ++passed;
        printf("PASS: %s\n", name);
    } else {
        ++failed;
        printf("FAIL: %s\n", name);
    }
}


void app_main(void)
{
    printf("\nANT61 ERROR HANDLER TARGET VERIFICATION\n");

    error_info_t info;

    info = error_describe(ERR_NONE);

    check(info.action == ERROR_ACTION_NONE,
          "No error");

    info = error_describe(
        error_from_parser_status(PARSER_ERR_DIV_ZERO)
    );

    check(info.category == ERROR_CATEGORY_APPLICATION
          && info.action == ERROR_ACTION_RESPOND_ERROR,
          "Mathematical error classification");

    info = error_describe(
        error_from_packet_status(PACKET_ERR_CRC)
    );

    check(info.category == ERROR_CATEGORY_COMMUNICATION
          && info.action == ERROR_ACTION_DISCARD,
          "CRC fault classification");

    info = error_describe(ERR_COMM_TIMEOUT);

    check(info.action == ERROR_ACTION_RETRY,
          "Timeout recovery");

    info = error_describe(ERR_RETRY_EXHAUSTED);

    check(info.action == ERROR_ACTION_ABORT_TRANSACTION,
          "Retry exhaustion");

    info = error_describe(ERR_INTERNAL_FAILURE);

    check(info.severity == ERROR_SEVERITY_CRITICAL
          && info.action == ERROR_ACTION_ENTER_FAULT_STATE,
          "Internal fault");

    info = error_describe((error_code_t)999);

    check(info.code == ERR_UNKNOWN
          && info.action == ERROR_ACTION_ABORT_OPERATION,
          "Unknown diagnostic");

    check(strcmp(error_code_name(ERR_MATH_DOMAIN),
                 "ERR_MATH_DOMAIN") == 0,
          "Diagnostic name");

    printf("\nPassed: %u | Failed: %u\n",
           passed, failed);
}