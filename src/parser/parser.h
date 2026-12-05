
#ifndef CMINOR_PARSER_H
#define CMINOR_PARSER_H

#include "ast.h"

#include <stdbool.h>
#include <stddef.h>

#define CMINOR_MAX_FUNCTIONS 32
#define CMINOR_MAX_PARAMETERS 6
#define CMINOR_MAX_LOCALS_PER_BLOCK 64
#define CMINOR_MAX_NESTING_DEPTH 16
#define CMINOR_MAX_SYNTAX_ERRORS 10

typedef struct {
    const TokenList *tokens;
    size_t current;
    const char *source_path;
    char *error_message;
    size_t error_count;
    size_t block_depth;
    size_t expression_depth;
    size_t unary_depth;
    bool panic;
} Parser;

void parser_init(
    Parser *parser,
    const TokenList *tokens,
    const char *source_path
);

bool parser_parse(Parser *parser, AstProgram *program);

void parser_free(Parser *parser);

#endif
