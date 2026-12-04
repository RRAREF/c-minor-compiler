#ifndef CMINOR_SEMANTIC_DUMP_H
#define CMINOR_SEMANTIC_DUMP_H

#include "semantic.h"

#include <stdio.h>

bool semantic_dump_symbols(
    FILE *output,
    const AstProgram *program,
    const SemanticResult *result
);

#endif
