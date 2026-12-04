#ifndef CMINOR_TOKEN_H
#define CMINOR_TOKEN_H

#define CMINOR_MAX_TOKENS 4000

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TOK_EOF,
    TOK_IDENTIFIER,
    TOK_INT_LITERAL,

    TOK_INT,
    TOK_VOID,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_FOR,
    TOK_BREAK,
    TOK_CONTINUE,
    TOK_RETURN,

    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_COMMA,
    TOK_SEMICOLON,

    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,

    TOK_LESS,
    TOK_LESS_EQUAL,
    TOK_GREATER,
    TOK_GREATER_EQUAL,
    TOK_EQUAL_EQUAL,
    TOK_BANG_EQUAL,
    TOK_BANG,
    TOK_AND_AND,
    TOK_OR_OR,
    TOK_ASSIGN
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;
    int32_t int_value;
    const char *source_path;
    size_t line;
    size_t column;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

const char *token_type_name(TokenType type);
void token_list_free(TokenList *tokens);

#endif
