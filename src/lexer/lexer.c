#include "lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char peek(const Lexer *lexer) {
    if (lexer->current >= lexer->length) {
        return '\0';
    }

    return lexer->source[lexer->current];
}

static char peek_next(const Lexer *lexer) {
    if (lexer->current + 1 >= lexer->length) {
        return '\0';
    }

    return lexer->source[lexer->current + 1];
}

static char advance(Lexer *lexer) {
    char c = peek(lexer);

    if (c == '\0') {
        return c;
    }

    if (c != '\n' &&
        !(c == '\r' && peek_next(lexer) == '\n') &&
        lexer->column > CMINOR_MAX_LINE_LENGTH) {
        lexer->line_too_long = true;
        lexer->line_too_long_number = lexer->line;
    }

    lexer->current++;

    if (c == '\n') {
        lexer->line++;
        lexer->column = 1;
        lexer->line_has_token = false;
    } else {
        lexer->column++;
    }

    return c;
}

static bool match(Lexer *lexer, char expected) {
    if (peek(lexer) != expected) {
        return false;
    }

    advance(lexer);
    return true;
}

static char *copy_lexeme(const Lexer *lexer) {
    size_t length = lexer->current - lexer->start;
    char *copy = malloc(length + 1);

    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, lexer->source + lexer->start, length);
    copy[length] = '\0';

    return copy;
}

static bool set_error(Lexer *lexer, const char *code,
                      const char *message) {
    free(lexer->error_message);
    lexer->error_message = NULL;

    int length = snprintf(NULL, 0, "error[%s]: %s at %s:%zu:%zu",
                          code, message, lexer->source_path,
                          lexer->start_line, lexer->start_column);

    if (length < 0) {
        return false;
    }

    lexer->error_message = malloc((size_t)length + 1);

    if (lexer->error_message == NULL) {
        return false;
    }

    snprintf(lexer->error_message, (size_t)length + 1,
             "error[%s]: %s at %s:%zu:%zu",
             code, message, lexer->source_path,
             lexer->start_line, lexer->start_column);

    return false;
}

void lexer_init(Lexer *lexer, const char *source,
                const char *source_path) {
    if (lexer == NULL) {
        return;
    }

    memset(lexer, 0, sizeof(*lexer));

    lexer->source = source;
    lexer->source_path = source_path != NULL ? source_path : "<input>";
    lexer->length = source != NULL ? strlen(source) : 0;
    lexer->line = 1;
    lexer->column = 1;
    lexer->start_line = 1;
    lexer->start_column = 1;
}

void lexer_free(Lexer *lexer) {
    if (lexer == NULL) {
        return;
    }

    free(lexer->error_message);
    lexer->error_message = NULL;
}

static bool is_ascii_alpha(char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z');
}

static bool is_ascii_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool is_identifier_start(char c) {
    return is_ascii_alpha(c) || c == '_';
}

static bool is_identifier_part(char c) {
    return is_identifier_start(c) || is_ascii_digit(c);
}

static TokenType keyword_type(const char *text) {
    static const struct {
        const char *name;
        TokenType type;
    } keywords[] = {
        {"int", TOK_INT},
        {"void", TOK_VOID},
        {"if", TOK_IF},
        {"else", TOK_ELSE},
        {"while", TOK_WHILE},
        {"for", TOK_FOR},
        {"break", TOK_BREAK},
        {"continue", TOK_CONTINUE},
        {"return", TOK_RETURN}
    };

    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
        if (strcmp(text, keywords[i].name) == 0) {
            return keywords[i].type;
        }
    }

    return TOK_IDENTIFIER;
}

static bool is_reserved_word(const char *text) {
    static const char *reserved[] = {
        "alignas", "alignof", "auto", "bool", "case", "char",
        "const", "constexpr", "default", "do", "double",
        "enum", "extern", "false", "float", "goto", "inline",
        "long", "nullptr", "register", "restrict", "short",
        "signed", "sizeof", "static", "static_assert",
        "struct", "switch", "thread_local", "true", "typedef",
        "typeof", "typeof_unqual", "union", "unsigned",
        "volatile", "_Alignas", "_Alignof",
        "_Atomic", "_BitInt", "_Bool", "_Complex",
        "_Decimal32", "_Decimal64", "_Decimal128",
        "_Generic", "_Imaginary", "_Noreturn",
        "_Static_assert", "_Thread_local"
    };

    for (size_t i = 0; i < sizeof(reserved) / sizeof(reserved[0]); i++) {
        if (strcmp(text, reserved[i]) == 0) {
            return true;
        }
    }

    return false;
}

static bool add_token(Lexer *lexer, TokenList *tokens,
                      TokenType type, int32_t int_value) {
    if (tokens->count == tokens->capacity) {
        size_t new_capacity = tokens->capacity == 0
                                  ? 8
                                  : tokens->capacity * 2;

        if (new_capacity < tokens->capacity ||
            new_capacity > SIZE_MAX / sizeof(Token)) {
            return set_error(lexer, "INTERNAL_ERROR",
                             "Token list capacity overflow");
        }

        Token *new_items = realloc(
            tokens->items, new_capacity * sizeof(Token)
        );

        if (new_items == NULL) {
            return set_error(lexer, "INTERNAL_ERROR",
                             "Unable to allocate token list");
        }

        tokens->items = new_items;
        tokens->capacity = new_capacity;
    }

    char *lexeme = copy_lexeme(lexer);

    if (lexeme == NULL) {
        return set_error(lexer, "INTERNAL_ERROR",
                         "Unable to allocate token lexeme");
    }

    Token token = {
        .type = type,
        .lexeme = lexeme,
        .int_value = int_value,
        .source_path = lexer->source_path,
        .line = lexer->start_line,
        .column = lexer->start_column
    };

    tokens->items[tokens->count++] = token;
    lexer->line_has_token = true;

    return true;
}

static bool scan_identifier(Lexer *lexer, TokenList *tokens) {
    while (is_identifier_part(peek(lexer))) {
        advance(lexer);
    }

    char *text = copy_lexeme(lexer);

    if (text == NULL) {
        return set_error(lexer, "INTERNAL_ERROR",
                         "Unable to allocate identifier");
    }

    if (is_reserved_word(text)) {
        free(text);
        return set_error(lexer, "UNSUPPORTED_FEATURE",
                         "Reserved C keyword is not supported");
    }

    TokenType type = keyword_type(text);
    free(text);

    return add_token(lexer, tokens, type, 0);
}

static bool scan_number(Lexer *lexer, TokenList *tokens) {
    while (is_identifier_part(peek(lexer)) || peek(lexer) == '.') {
        advance(lexer);
    }

    size_t length = lexer->current - lexer->start;
    const char *text = lexer->source + lexer->start;

    if (text[0] == '0' && length > 1) {
        return set_error(lexer, "UNSUPPORTED_FEATURE",
                         "Leading zeros and non-decimal literals are not supported");
    }

    uint64_t value = 0;

    for (size_t i = 0; i < length; i++) {
        char c = text[i];

        if (!is_ascii_digit(c)) {
            return set_error(lexer, "UNSUPPORTED_FEATURE",
                             "Unsupported integer literal format");
        }

        unsigned int digit = (unsigned int)(c - '0');

        if (value > (UINT64_C(2147483647) - digit) / 10) {
            return set_error(lexer, "UNSUPPORTED_FEATURE",
                             "Integer literal exceeds signed 32-bit range");
        }

        value = value * 10 + digit;
    }

    return add_token(lexer, tokens, TOK_INT_LITERAL, (int32_t)value);
}

static bool skip_ignored(Lexer *lexer) {
    for (;;) {
        char c = peek(lexer);

        if (c == ' ' || c == '\t' || c == '\v' || c == '\f' ||
            c == '\n' || (c == '\r' && peek_next(lexer) == '\n')) {
            advance(lexer);
            continue;
        }

        if (c == '/' && peek_next(lexer) == '/') {
            while (peek(lexer) != '\0' && peek(lexer) != '\n') {
                advance(lexer);
            }
            continue;
        }

        if (c == '/' && peek_next(lexer) == '*') {
            lexer->start = lexer->current;
            lexer->start_line = lexer->line;
            lexer->start_column = lexer->column;

            advance(lexer);
            advance(lexer);

            while (peek(lexer) != '\0' &&
                   !(peek(lexer) == '*' && peek_next(lexer) == '/')) {
                advance(lexer);
            }

            if (peek(lexer) == '\0') {
                return set_error(lexer, "LEXICAL_ERROR",
                                 "Block comment is not terminated");
            }

            advance(lexer);
            advance(lexer);
            continue;
        }

        return true;
    }
}

static bool scan_operator(Lexer *lexer, TokenList *tokens) {
    char c = advance(lexer);

    switch (c) {
        case '(':
            return add_token(lexer, tokens, TOK_LPAREN, 0);
        case ')':
            return add_token(lexer, tokens, TOK_RPAREN, 0);
        case '{':
            return add_token(lexer, tokens, TOK_LBRACE, 0);
        case '}':
            return add_token(lexer, tokens, TOK_RBRACE, 0);
        case ',':
            return add_token(lexer, tokens, TOK_COMMA, 0);
        case ';':
            return add_token(lexer, tokens, TOK_SEMICOLON, 0);

        case '+':
            if (peek(lexer) == '+' || peek(lexer) == '=') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Increment and compound assignment operators are not supported");
            }
            return add_token(lexer, tokens, TOK_PLUS, 0);

        case '-':
            if (peek(lexer) == '-' || peek(lexer) == '=' ||
                peek(lexer) == '>') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "This minus-based operator is not supported");
            }
            return add_token(lexer, tokens, TOK_MINUS, 0);

        case '*':
            if (peek(lexer) == '=') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Compound assignment is not supported");
            }
            return add_token(lexer, tokens, TOK_STAR, 0);

        case '/':
            if (peek(lexer) == '=') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Compound assignment is not supported");
            }
            return add_token(lexer, tokens, TOK_SLASH, 0);

        case '%':
            if (peek(lexer) == '=') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Compound assignment is not supported");
            }
            return add_token(lexer, tokens, TOK_PERCENT, 0);

        case '<':
            if (match(lexer, '=')) {
                return add_token(lexer, tokens, TOK_LESS_EQUAL, 0);
            }
            if (peek(lexer) == '<') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Bit-shift operators are not supported");
            }
            return add_token(lexer, tokens, TOK_LESS, 0);

        case '>':
            if (match(lexer, '=')) {
                return add_token(lexer, tokens, TOK_GREATER_EQUAL, 0);
            }
            if (peek(lexer) == '>') {
                return set_error(lexer, "UNSUPPORTED_FEATURE",
                                 "Bit-shift operators are not supported");
            }
            return add_token(lexer, tokens, TOK_GREATER, 0);

        case '=':
            if (match(lexer, '=')) {
                return add_token(lexer, tokens, TOK_EQUAL_EQUAL, 0);
            }
            return add_token(lexer, tokens, TOK_ASSIGN, 0);

        case '!':
            if (match(lexer, '=')) {
                return add_token(lexer, tokens, TOK_BANG_EQUAL, 0);
            }
            return add_token(lexer, tokens, TOK_BANG, 0);

        case '&':
            if (match(lexer, '&')) {
                return add_token(lexer, tokens, TOK_AND_AND, 0);
            }
            return set_error(lexer, "UNSUPPORTED_FEATURE",
                             "Bitwise AND is not supported");

        case '|':
            if (match(lexer, '|')) {
                return add_token(lexer, tokens, TOK_OR_OR, 0);
            }
            return set_error(lexer, "UNSUPPORTED_FEATURE",
                             "Bitwise OR is not supported");

        case '[':
        case ']':
        case '.':
        case ':':
        case '^':
        case '~':
        case '?':
            return set_error(lexer, "UNSUPPORTED_FEATURE",
                             "This operator is not supported");

        default:
            return set_error(lexer, "LEXICAL_ERROR",
                             "Unrecognized character");
    }
}

bool lexer_scan_tokens(Lexer *lexer, TokenList *tokens) {
    if (lexer == NULL || tokens == NULL) {
        return false;
    }

    if (lexer->source == NULL) {
        return set_error(
            lexer,
            "INTERNAL_ERROR",
            "Source input must not be NULL"
        );
    }

    if (lexer->length > CMINOR_MAX_SOURCE_BYTES) {
        return set_error(
            lexer,
            "LIMIT_ERROR",
            "Source file exceeds the 32 KiB limit"
        );
    }

    while (true) {
        if (!skip_ignored(lexer)) {
            return false;
        }

        if (lexer->line_too_long) {
            lexer->start_line = lexer->line_too_long_number;
            lexer->start_column = CMINOR_MAX_LINE_LENGTH + 1;
            return set_error(
                lexer,
                "LIMIT_ERROR",
                "Source line exceeds the 2048-character limit"
            );
        }

        lexer->start = lexer->current;
        lexer->start_line = lexer->line;
        lexer->start_column = lexer->column;

        char c = peek(lexer);

        if (c == '\0') {
            if (tokens->count > CMINOR_MAX_TOKENS) {
                return set_error(
                    lexer,
                    "LIMIT_ERROR",
                    "Source exceeds the 4000-token limit"
                );
            }

            return add_token(lexer, tokens, TOK_EOF, 0);
        }

        if (tokens->count >= CMINOR_MAX_TOKENS) {
            return set_error(
                lexer,
                "LIMIT_ERROR",
                "Source exceeds the 4000-token limit"
            );
        }

        if (c == '#' || (c == '%' && peek_next(lexer) == ':')) {
            if (!lexer->line_has_token) {
                return set_error(
                    lexer,
                    "UNSUPPORTED_PREPROCESSING_DIRECTIVE",
                    "Preprocessing directives are not supported"
                );
            }

            return set_error(
                lexer,
                "LEXICAL_ERROR",
                "Preprocessing marker is not valid here"
            );
        }

        if (c == '\\' &&
            (peek_next(lexer) == '\n' ||
             (peek_next(lexer) == '\r' &&
              lexer->current + 2 < lexer->length &&
              lexer->source[lexer->current + 2] == '\n'))) {
            return set_error(
                lexer,
                "UNSUPPORTED_LINE_SPLICING",
                "Backslash-newline line splicing is not supported"
            );
        }

        if ((unsigned char)c >= 128) {
            return set_error(
                lexer,
                "UNSUPPORTED_FEATURE",
                "Non-ASCII source characters are not supported"
            );
        }

        if (is_identifier_start(c)) {
            if (!scan_identifier(lexer, tokens)) {
                return false;
            }
            continue;
        }

        if (is_ascii_digit(c)) {
            if (!scan_number(lexer, tokens)) {
                return false;
            }
            continue;
        }

        if (c == '"') {
            return set_error(
                lexer,
                "UNSUPPORTED_FEATURE",
                "String literals are not supported"
            );
        }

        if (c == '\'') {
            return set_error(
                lexer,
                "UNSUPPORTED_FEATURE",
                "Character literals are not supported"
            );
        }

        if (!scan_operator(lexer, tokens)) {
            return false;
        }
    }
}
