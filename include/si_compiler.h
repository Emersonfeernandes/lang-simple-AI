#ifndef SI_COMPILER_H
#define SI_COMPILER_H

#include "si_common.h"
#include <stdbool.h>

/* Bytecode chunk memory management */
void si_chunk_init(SiChunk* chunk);
void si_chunk_free(SiChunk* chunk);

/* Compilation from .si source to in-memory SiChunk */
[[nodiscard]] bool si_compile_source(const char* source, SiChunk* out_chunk);
[[nodiscard]] bool si_compile_file(const char* source_path, SiChunk* out_chunk);

/* Binary serialization to/from .sic files and memory buffers */
[[nodiscard]] bool si_chunk_save(const SiChunk* chunk, const char* output_path);
[[nodiscard]] bool si_chunk_load(SiChunk* chunk, const char* input_path);
[[nodiscard]] bool si_chunk_load_memory(SiChunk* chunk, const uint8_t* data, size_t size);

#endif /* SI_COMPILER_H */
