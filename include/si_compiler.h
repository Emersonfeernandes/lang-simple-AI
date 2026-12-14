#ifndef SI_COMPILER_H
#define SI_COMPILER_H

#include "si_common.h"
#include <stdbool.h>

/* Gerenciamento de memória do Chunk de bytecode */
void si_chunk_init(SiChunk* chunk);
void si_chunk_free(SiChunk* chunk);

/* Compilação de código-fonte .si para SiChunk em memória */
bool si_compile_source(const char* source, SiChunk* out_chunk);
bool si_compile_file(const char* source_path, SiChunk* out_chunk);

/* Serialização binária para/de arquivo .sic e buffer em memória */
bool si_chunk_save(const SiChunk* chunk, const char* output_path);
bool si_chunk_load(SiChunk* chunk, const char* input_path);
bool si_chunk_load_memory(SiChunk* chunk, const uint8_t* data, size_t size);

#endif /* SI_COMPILER_H */
