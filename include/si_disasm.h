#ifndef SI_DISASM_H
#define SI_DISASM_H

#include "si_common.h"

/* Imprime todas as tabelas e instruções legíveis de um SiChunk compilado */
void si_disassemble_chunk(const SiChunk* chunk, const char* title);

#endif /* SI_DISASM_H */
