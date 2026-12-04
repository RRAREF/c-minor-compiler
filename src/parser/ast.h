#ifndef CMINOR_AST_H
#define CMINOR_AST_H

#include "../lexer/token.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Source locations */

typedef struct {
    size_t line;
    size_t column;
} AstSourceLocation;

typedef struct {
    const char *source_path;
    AstSourceLocation start;
    AstSourceLocation end;
} AstSourceSpan;

/* Data types */

typedef enum {
    AST_TYPE_INT,
    AST_TYPE_VOID
} AstType;

/* Forward declarations */

typedef struct AstExpr AstExpr;
typedef struct AstStmt AstStmt;
typedef struct AstBlock AstBlock;
typedef struct AstVarDecl AstVarDecl;
typedef struct AstFunction AstFunction;
typedef struct SemanticSymbol SemanticSymbol;

/* Function parameters */

typedef struct {
    char *name;
    AstSourceSpan span;
    SemanticSymbol *symbol;
} AstParameter;

/* Expression semantic annotations */

typedef enum {
    AST_EXPR_TYPE_UNKNOWN,
    AST_EXPR_TYPE_INT,
    AST_EXPR_TYPE_VOID
} AstExprType;

/* Expressions */

typedef enum {
    AST_EXPR_INTEGER,
    AST_EXPR_IDENTIFIER,
    AST_EXPR_GROUP,
    AST_EXPR_UNARY,
    AST_EXPR_BINARY,
    AST_EXPR_ASSIGNMENT,
    AST_EXPR_CALL
} AstExprKind;

struct AstExpr {
    AstExprKind kind;
    AstSourceSpan span;
    AstExprType semantic_type;
    bool is_modifiable_lvalue;
    SemanticSymbol *resolved_symbol;

    union {
        int32_t integer_value;

        char *identifier;

        struct {
            AstExpr *expression;
        } group;

        struct {
            TokenType operator;
            AstExpr *operand;
        } unary;

        struct {
            TokenType operator;
            AstExpr *left;
            AstExpr *right;
        } binary;

        struct {
            AstExpr *target;
            AstExpr *value;
        } assignment;

        struct {
            char *callee;
            AstExpr **arguments;
            size_t argument_count;
        } call;
    } as;
};

/* Local variable declarations */

struct AstVarDecl {
    char *name;
    AstType type;
    AstExpr *initializer;
    AstSourceSpan span;
    SemanticSymbol *symbol;
};

/* Block items */

typedef enum {
    AST_BLOCK_ITEM_DECL,
    AST_BLOCK_ITEM_STMT
} AstBlockItemKind;

typedef struct {
    AstBlockItemKind kind;

    union {
        AstVarDecl *declaration;
        AstStmt *statement;
    } as;

    AstSourceSpan span;
} AstBlockItem;

struct AstBlock {
    AstBlockItem *items;
    size_t item_count;
    AstSourceSpan span;
};

/* For-loop initializer */

typedef enum {
    AST_FOR_INIT_EMPTY,
    AST_FOR_INIT_EXPR,
    AST_FOR_INIT_DECL
} AstForInitKind;

typedef struct {
    AstForInitKind kind;

    union {
        AstExpr *expression;
        AstVarDecl *declaration;
    } as;
} AstForInit;

/* Statements */

typedef enum {
    AST_STMT_EMPTY,
    AST_STMT_EXPR,
    AST_STMT_BLOCK,
    AST_STMT_IF,
    AST_STMT_WHILE,
    AST_STMT_FOR,
    AST_STMT_BREAK,
    AST_STMT_CONTINUE,
    AST_STMT_RETURN
} AstStmtKind;

struct AstStmt {
    AstStmtKind kind;
    AstSourceSpan span;

    union {
        AstExpr *expression;

        AstBlock *block;

        struct {
            AstExpr *condition;
            AstStmt *then_branch;
            AstStmt *else_branch;
        } if_stmt;

        struct {
            AstExpr *condition;
            AstStmt *body;
        } while_stmt;

        struct {
            AstForInit initializer;
            AstExpr *condition;
            AstExpr *update;
            AstStmt *body;
        } for_stmt;

        struct {
            AstExpr *expression;
        } return_stmt;
    } as;
};

/* Functions */

struct AstFunction {
    char *name;
    AstType return_type;

    AstParameter *parameters;
    size_t parameter_count;

    bool is_definition;
    AstBlock *body;

    AstSourceSpan span;
    SemanticSymbol *symbol;
};

/* Complete program */

typedef struct {
    AstFunction **functions;
    size_t function_count;
} AstProgram;

/* Memory management */

void ast_function_free(AstFunction *function);
void ast_program_free(AstProgram *program);

#endif