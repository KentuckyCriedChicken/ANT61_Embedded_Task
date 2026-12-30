#include "error_handler.h"

/*
 * Internal immutable diagnostic descriptor.
 * Recovery actions are recommendations only.
 */
typedef struct {
    error_category_t category;
    error_severity_t severity;
    error_action_t action;
    const char *name;

} error_definition_t;


/*
 * Designated initialisers ensure that each entry
 * corresponds to its diagnostic identifier.
 */
static const error_definition_t definitions[] = {

    [ERR_NONE] = {
        ERROR_CATEGORY_NONE,
        ERROR_SEVERITY_INFO,
        ERROR_ACTION_NONE,
        "ERR_NONE"
    },

    [ERR_EXPRESSION_LENGTH] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_EXPRESSION_LENGTH"
    },

    [ERR_EXPRESSION_SYNTAX] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_EXPRESSION_SYNTAX"
    },

    [ERR_UNSUPPORTED_OPERATION] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_UNSUPPORTED_OPERATION"
    },

    [ERR_DIVISION_BY_ZERO] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_DIVISION_BY_ZERO"
    },

    [ERR_MATH_DOMAIN] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_MATH_DOMAIN"
    },

    [ERR_NUMERIC_OVERFLOW] = {
        ERROR_CATEGORY_APPLICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_RESPOND_ERROR,
        "ERR_NUMERIC_OVERFLOW"
    },

    [ERR_CRC_MISMATCH] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_DISCARD,
        "ERR_CRC_MISMATCH"
    },

    [ERR_MALFORMED_PACKET] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_DISCARD,
        "ERR_MALFORMED_PACKET"
    },

    [ERR_UNSUPPORTED_PACKET] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_DISCARD,
        "ERR_UNSUPPORTED_PACKET"
    },

    [ERR_UNEXPECTED_RESPONSE] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_WARNING,
        ERROR_ACTION_DISCARD,
        "ERR_UNEXPECTED_RESPONSE"
    },

    [ERR_COMM_TIMEOUT] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_RETRY,
        "ERR_COMM_TIMEOUT"
    },

    [ERR_RETRY_EXHAUSTED] = {
        ERROR_CATEGORY_COMMUNICATION,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_ABORT_TRANSACTION,
        "ERR_RETRY_EXHAUSTED"
    },

    [ERR_UART_FAILURE] = {
        ERROR_CATEGORY_SYSTEM,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_ABORT_OPERATION,
        "ERR_UART_FAILURE"
    },

    [ERR_INVALID_ARGUMENT] = {
        ERROR_CATEGORY_INTERNAL,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_ABORT_OPERATION,
        "ERR_INVALID_ARGUMENT"
    },

    [ERR_CAPACITY_EXCEEDED] = {
        ERROR_CATEGORY_INTERNAL,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_ABORT_OPERATION,
        "ERR_CAPACITY_EXCEEDED"
    },

    [ERR_INVALID_STATE] = {
        ERROR_CATEGORY_INTERNAL,
        ERROR_SEVERITY_CRITICAL,
        ERROR_ACTION_ENTER_FAULT_STATE,
        "ERR_INVALID_STATE"
    },

    [ERR_INTERNAL_FAILURE] = {
        ERROR_CATEGORY_INTERNAL,
        ERROR_SEVERITY_CRITICAL,
        ERROR_ACTION_ENTER_FAULT_STATE,
        "ERR_INTERNAL_FAILURE"
    },

    [ERR_INITIALISATION_FAILURE] = {
        ERROR_CATEGORY_SYSTEM,
        ERROR_SEVERITY_CRITICAL,
        ERROR_ACTION_ENTER_FAULT_STATE,
        "ERR_INITIALISATION_FAILURE"
    },

    [ERR_UNKNOWN] = {
        ERROR_CATEGORY_INTERNAL,
        ERROR_SEVERITY_ERROR,
        ERROR_ACTION_ABORT_OPERATION,
        "ERR_UNKNOWN"
    }
};


_Static_assert(
    sizeof(definitions) / sizeof(definitions[0])
        == ERR_UNKNOWN + 1u,
    "Error definition table size mismatch"
);


/*
 * Normalise invalid diagnostic identifiers before
 * accessing the definition table.
 */
static error_code_t normalise_code(error_code_t code)
{
    if ((unsigned int)code >
        (unsigned int)ERR_UNKNOWN) {

        return ERR_UNKNOWN;
    }

    return code;
}


error_info_t error_describe(error_code_t code)
{
    code = normalise_code(code);

    const error_definition_t *definition =
        &definitions[code];

    error_info_t info = {
        .code = code,
        .category = definition->category,
        .severity = definition->severity,
        .action = definition->action
    };

    return info;
}


const char *error_code_name(error_code_t code)
{
    code = normalise_code(code);

    return definitions[code].name;
}


error_code_t error_from_parser_status(
    parser_status_t status
)
{
    switch (status) {

        case PARSER_OK:
            return ERR_NONE;

        case PARSER_ERR_NULL_ARGUMENT:
            return ERR_INVALID_ARGUMENT;

        case PARSER_ERR_LENGTH:
            return ERR_EXPRESSION_LENGTH;

        case PARSER_ERR_SYNTAX:
            return ERR_EXPRESSION_SYNTAX;

        case PARSER_ERR_UNSUPPORTED:
            return ERR_UNSUPPORTED_OPERATION;

        case PARSER_ERR_DIV_ZERO:
            return ERR_DIVISION_BY_ZERO;

        case PARSER_ERR_DOMAIN:
            return ERR_MATH_DOMAIN;

        case PARSER_ERR_OVERFLOW:
            return ERR_NUMERIC_OVERFLOW;

        case PARSER_ERR_CAPACITY:
            return ERR_CAPACITY_EXCEEDED;

        case PARSER_ERR_INTERNAL:
            return ERR_INTERNAL_FAILURE;

        default:
            return ERR_UNKNOWN;
    }
}


error_code_t error_from_packet_status(
    packet_status_t status
)
{
    switch (status) {

        case PACKET_OK:
            return ERR_NONE;

        case PACKET_ERR_NULL_ARGUMENT:
            return ERR_INVALID_ARGUMENT;

        case PACKET_ERR_BUFFER_TOO_SMALL:
            return ERR_CAPACITY_EXCEEDED;

        case PACKET_ERR_FRAME_LENGTH:
        case PACKET_ERR_COBS:
        case PACKET_ERR_PAYLOAD_LENGTH:
        case PACKET_ERR_PAYLOAD_FORMAT:
            return ERR_MALFORMED_PACKET;

        case PACKET_ERR_CRC:
            return ERR_CRC_MISMATCH;

        case PACKET_ERR_VERSION:
        case PACKET_ERR_MESSAGE_TYPE:
            return ERR_UNSUPPORTED_PACKET;

        default:
            return ERR_UNKNOWN;
    }
}