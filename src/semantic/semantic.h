#ifndef CMINOR_SEMANTIC_H
#define CMINOR_SEMANTIC_H

#include "../parser/ast.h"

#include <stdbool.h>
#include <stddef.h>

/* Opaque semantic structures. */

typedef struct SemanticSymbol SemanticSymbol;
typedef struct SemanticScope SemanticScope;

/* Public symbol categories. */

typedef enum {
    SEMANTIC_SYMBOL_VARIABLE,
    SEMANTIC_SYMBOL_PARAMETER,
    SEMANTIC_SYMBOL_FUNCTION
} SemanticSymbolKind;

/* Semantic diagnostic categories. */

typedef enum {
    SEMANTIC_DIAGNOSTIC_NAME_ERROR,
    SEMANTIC_DIAGNOSTIC_TYPE_ERROR,
    SEMANTIC_DIAGNOSTIC_CALL_ERROR,
    SEMANTIC_DIAGNOSTIC_RETURN_ERROR,
    SEMANTIC_DIAGNOSTIC_CONTROL_FLOW_ERROR,
    SEMANTIC_DIAGNOSTIC_LIMIT_ERROR,
    SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR
} SemanticDiagnosticCode;

/* A semantic diagnostic with its source location. */

typedef enum {
    SEMANTIC_SEVERITY_ERROR,
    SEMANTIC_SEVERITY_WARNING,
    SEMANTIC_SEVERITY_NOTE
} SemanticDiagnosticSeverity;

typedef struct {
    SemanticDiagnosticCode code;
    SemanticDiagnosticSeverity severity;
    char *message;
    AstSourceSpan span;
} SemanticDiagnostic;

/*
 * Owns semantic symbols, scopes, and diagnostics.
 *
 * AST references to SemanticSymbol are non-owning.
 * Keep this result alive while accessing semantic annotations
 * stored in the AST.
 */

typedef struct {
    SemanticSymbol **symbols;
    size_t symbol_count;

    SemanticScope **scopes;
    size_t scope_count;

    SemanticDiagnostic *diagnostics;
    size_t diagnostic_count;

    bool success;
} SemanticResult;

/* Semantic analysis interface. */

void semantic_result_init(SemanticResult *result);

bool semantic_analyze(
    AstProgram *program,
    SemanticResult *result
);

void semantic_result_free(SemanticResult *result);

/* Diagnostic utilities. */

const char *semantic_diagnostic_code_name(
    SemanticDiagnosticCode code
);

/* Semantic result inspection. */

size_t semantic_result_symbol_count(
    const SemanticResult *result
);

const SemanticSymbol *semantic_result_symbol_at(
    const SemanticResult *result,
    size_t index
);

size_t semantic_result_scope_count(
    const SemanticResult *result
);

const SemanticScope *semantic_result_scope_at(
    const SemanticResult *result,
    size_t index
);

/* Symbol inspection. */

const char *semantic_symbol_name(
    const SemanticSymbol *symbol
);

SemanticSymbolKind semantic_symbol_kind(
    const SemanticSymbol *symbol
);

const char *semantic_symbol_kind_name(
    SemanticSymbolKind kind
);

AstType semantic_symbol_type(
    const SemanticSymbol *symbol
);

const SemanticScope *semantic_symbol_scope(
    const SemanticSymbol *symbol
);

AstSourceSpan semantic_symbol_span(
    const SemanticSymbol *symbol
);

size_t semantic_symbol_parameter_count(
    const SemanticSymbol *symbol
);

bool semantic_symbol_parameter_type(
    const SemanticSymbol *symbol,
    size_t index,
    AstType *type
);

bool semantic_symbol_is_defined(
    const SemanticSymbol *symbol
);

bool semantic_result_find_symbol_index(
    const SemanticResult *result,
    const SemanticSymbol *symbol,
    size_t *index
);

/* Scope inspection. */

const SemanticScope *semantic_scope_parent(
    const SemanticScope *scope
);

size_t semantic_scope_depth(
    const SemanticScope *scope
);

AstSourceSpan semantic_scope_span(
    const SemanticScope *scope
);

size_t semantic_scope_symbol_count(
    const SemanticScope *scope
);

const SemanticSymbol *semantic_scope_symbol_at(
    const SemanticScope *scope,
    size_t index
);

#endif
