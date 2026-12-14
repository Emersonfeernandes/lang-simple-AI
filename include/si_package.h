#ifndef SI_PACKAGE_H
#define SI_PACKAGE_H

#include "si_common.h"
#include <stdbool.h>
#include <stddef.h>

#define SI_BUNDLE_MAGIC   0x45584553U /* "SEXE" */
#define SI_BUNDLE_VERSION 1U

/* Obtém o caminho absoluto do executável atual (Windows/POSIX) */
bool si_get_self_exe_path(const char* argv0, char* out_buf, size_t out_size);

/* Empacota stub_exe + bytecode .sic em um executável autônomo (2 cliques) */
bool si_package_build_exe(const char* stub_exe_path, const char* sic_path, const char* out_exe_path);

/* Verifica se o executável atual contém um bytecode .sic embutido e o carrega */
bool si_package_load_self(const char* argv0, SiChunk* out_chunk);

#endif /* SI_PACKAGE_H */
