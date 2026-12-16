#ifndef SI_CODEGEN_C_H
#define SI_CODEGEN_C_H

#include "si_common.h"
#include <stdbool.h>

/*
 * Transpiles a compiled SiChunk (including resolved 'use' imports, structs,
 * fn functions, loops, arrays, and cooperative wait() coroutines) into a
 * self-contained, zero-malloc C11 source file compilable with -O3 -march=native.
 *
 * If emit_standalone_main is true, appends a complete 60 FPS main() runner.
 */
bool si_codegen_emit_c(const SiChunk* chunk, const char* output_c_path,
                       const char* source_name, bool emit_standalone_main);

#endif /* SI_CODEGEN_C_H */
