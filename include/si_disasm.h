#ifndef SI_DISASM_H
#define SI_DISASM_H

#include "si_common.h"

/* Prints all tables and human-readable instructions of a compiled SiChunk */
void si_disassemble_chunk(const SiChunk* chunk, const char* title);

#endif /* SI_DISASM_H */
