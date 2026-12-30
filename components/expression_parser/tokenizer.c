#include "parser_internal.h"

#include <string.h>

static bool is_space(char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

static bool is_digit(char ch)
{
    return ch >= '0' && ch <= '9';
}

static parser_status_t report(parser_error_t *error, parser_status_t status, size_t position)
{
    if (error) {
        error->status = status;
        error->position = position;
    }
    return status;
}

static parser_status_t append(token_t *tokens, size_t capacity, size_t *used,
                              token_t token, parser_error_t *error)
{
    if (*used >= capacity) {
        return report(error, PARSER_ERR_CAPACITY, token.position);
    }
    tokens[(*used)++] = token;
    return PARSER_OK;
}

static parser_status_t scan_decimal(const char *input, size_t length, size_t *cursor,
                                    double *value, parser_error_t *error)
{
    size_t start = *cursor;
    bool point = false;
    bool digit = false;
    double place = 0.1;
    while (*cursor < length) {
        char ch = input[*cursor];
        if (ch == '.') {
            if (point) {
                return report(error, PARSER_ERR_SYNTAX, *cursor);
            }
            point = true;
        } else if (is_digit(ch)) {
            digit = true;
            if (point) {
                *value += (ch - '0') * place;
                place *= 0.1;
            } else {
                *value = *value * 10.0 + (ch - '0');
            }
        } else {
            break;
        }
        ++*cursor;
    }
    return digit ? PARSER_OK : report(error, PARSER_ERR_SYNTAX, start);
}

parser_status_t parser_tokenize(const char *expression, size_t length, token_t *tokens,
                                size_t token_capacity, size_t *token_count, parser_error_t *error)
{
    if (token_count) {
        *token_count = 0;
    }
    if (!expression || !tokens || !token_count) {
        return report(error, PARSER_ERR_NULL_ARGUMENT, PARSER_NO_POSITION);
    }
    if (length == 0 || length > PARSER_MAX_EXPRESSION_LENGTH) {
        return report(error, PARSER_ERR_LENGTH, PARSER_NO_POSITION);
    }

    size_t used = 0;
    size_t i = 0;
    bool expect_operand = true;
    bool need_paren = false;
    while (i < length) {
        char ch = expression[i];
        if (is_space(ch)) {
            ++i;
            continue;
        }
        token_t token = {.position = (uint16_t)i};
        if (need_paren && ch != '(') {
            return report(error, PARSER_ERR_SYNTAX, i);
        }
        need_paren = false;
        if (is_digit(ch) || ch == '.') {
            if (!expect_operand) {
                return report(error, PARSER_ERR_SYNTAX, i);
            }
            token.type = TOKEN_NUMBER;
            parser_status_t status = scan_decimal(expression, length, &i, &token.value, error);
            if (status != PARSER_OK) {
                return status;
            }
        } else if (ch == 's' && length - i >= 4 && memcmp(expression + i, "sqrt", 4) == 0) {
            if (!expect_operand) {
                return report(error, PARSER_ERR_SYNTAX, i);
            }
            token.type = TOKEN_SQRT;
            need_paren = true;
            i += 4;
        } else {
            switch (ch) {
            case '+': token.type = expect_operand ? TOKEN_UNARY_PLUS : TOKEN_ADD; break;
            case '-': token.type = expect_operand ? TOKEN_UNARY_MINUS : TOKEN_SUBTRACT; break;
            case '*':
            case '/':
                if (expect_operand) {
                    return report(error, PARSER_ERR_SYNTAX, i);
                }
                token.type = ch == '*' ? TOKEN_MULTIPLY : TOKEN_DIVIDE;
                break;
            case '(':
                if (!expect_operand) {
                    return report(error, PARSER_ERR_SYNTAX, i);
                }
                token.type = TOKEN_LEFT_PAREN;
                break;
            case ')':
                if (expect_operand && used && tokens[used - 1].type != TOKEN_LEFT_PAREN) {
                    return report(error, PARSER_ERR_SYNTAX, i);
                }
                token.type = TOKEN_RIGHT_PAREN;
                break;
            default:
                return report(error, PARSER_ERR_UNSUPPORTED, i);
            }
            ++i;
        }
        parser_status_t status = append(tokens, token_capacity, &used, token, error);
        if (status != PARSER_OK) {
            return status;
        }
        expect_operand = token.type != TOKEN_NUMBER && token.type != TOKEN_RIGHT_PAREN;
    }
    /* An unmatched opening parenthesis belongs to the structural stage. */
    if (!used || (expect_operand && tokens[used - 1].type != TOKEN_LEFT_PAREN)) {
        return report(error, PARSER_ERR_SYNTAX, length);
    }
    *token_count = used;
    return report(error, PARSER_OK, PARSER_NO_POSITION);
}
