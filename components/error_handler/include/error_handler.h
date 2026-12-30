#ifndef ERROR_HANDLER_H
#define ERROR_HANDLER_H

#include "expression_parser.h"
#include "packet_handling.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ERR_NONE = 0,

    /* Application errors */
    ERR_EXPRESSION_LENGTH,
    ERR_EXPRESSION_SYNTAX,
    ERR_UNSUPPORTED_OPERATION,
    ERR_DIVISION_BY_ZERO,
    ERR_MATH_DOMAIN,
    ERR_NUMERIC_OVERFLOW,

    /* Communication errors */
    ERR_CRC_MISMATCH,
    ERR_MALFORMED_PACKET,
    ERR_UNSUPPORTED_PACKET,
    ERR_UNEXPECTED_RESPONSE,
    ERR_COMM_TIMEOUT,
    ERR_RETRY_EXHAUSTED,

    /* System and internal errors */
    ERR_UART_FAILURE,
    ERR_INVALID_ARGUMENT,
    ERR_CAPACITY_EXCEEDED,
    ERR_INVALID_STATE,
    ERR_INTERNAL_FAILURE,
    ERR_INITIALISATION_FAILURE,

    ERR_UNKNOWN

} error_code_t;


typedef enum {
    ERROR_CATEGORY_NONE = 0,
    ERROR_CATEGORY_APPLICATION,
    ERROR_CATEGORY_COMMUNICATION,
    ERROR_CATEGORY_INTERNAL,
    ERROR_CATEGORY_SYSTEM

} error_category_t;


typedef enum {
    ERROR_SEVERITY_INFO = 0,
    ERROR_SEVERITY_WARNING,
    ERROR_SEVERITY_ERROR,
    ERROR_SEVERITY_CRITICAL

} error_severity_t;


typedef enum {
    ERROR_ACTION_NONE = 0,
    ERROR_ACTION_RESPOND_ERROR,
    ERROR_ACTION_DISCARD,
    ERROR_ACTION_RETRY,
    ERROR_ACTION_ABORT_TRANSACTION,
    ERROR_ACTION_ABORT_OPERATION,
    ERROR_ACTION_ENTER_FAULT_STATE

} error_action_t;


typedef struct {
    error_code_t code;
    error_category_t category;
    error_severity_t severity;
    error_action_t action;

} error_info_t;


/* Return deterministic classification and recovery advice. */
error_info_t error_describe(error_code_t code);


/* Return an immutable diagnostic name. */
const char *error_code_name(error_code_t code);


/* Translate existing expression parser statuses. */
error_code_t error_from_parser_status(
    parser_status_t status
);


/* Translate existing packet handling statuses. */
error_code_t error_from_packet_status(
    packet_status_t status
);

#ifdef __cplusplus
}
#endif

#endif /* ERROR_HANDLER_H */