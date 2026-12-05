#ifndef CMINOR_LEXER_H
#define CMINOR_LEXER_H

#include "token.h"

#include <stdbool.h>
#include <stddef.h>

#define CMINOR_MAX_SOURCE_BYTES (32U * 1024U)
#define CMINOR_MAX_LINE_LENGTH 2048U

typedef struct {
    const char *source;
    const char *source_path;
    size_t length;
    size_t start;
    size_t current;
    size_t line;
    size_t column;
    size_t start_line;
    size_t start_column;
    bool line_has_token;
    bool line_too_long;
    size_t line_too_long_number;
    char *error_message;
} Lexer;

void lexer_init(Lexer *lexer, const char *source, const char *source_path);
bool lexer_scan_tokens(Lexer *lexer, TokenList *tokens);
void lexer_free(Lexer *lexer);

#endif
