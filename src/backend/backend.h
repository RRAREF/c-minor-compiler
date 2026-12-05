#ifndef CMINOR_BACKEND_H
#define CMINOR_BACKEND_H

#include "../ir/ir.h"

#include <stdbool.h>
#include <stdio.h>

/* Emit validated student IR as LLVM textual IR. */
bool backend_emit_llvm(const IrProgram *program, FILE *output);

#endif
