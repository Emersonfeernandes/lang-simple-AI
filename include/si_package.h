#ifndef SI_PACKAGE_H
#define SI_PACKAGE_H

#include "si_common.h"
#include <stdbool.h>
#include <stddef.h>

#define SI_BUNDLE_MAGIC           0x45584553U /* "SEXE" */
#define SI_BUNDLE_VERSION_CONSOLE 1U
#define SI_BUNDLE_VERSION_WINDOW  2U

/* Gets the absolute path of the currently running executable (Windows/POSIX) */
[[nodiscard]] bool si_get_self_exe_path(const char* argv0, char* out_buf, size_t out_size);

/* Bundles stub_exe + .sic bytecode into a standalone double-click executable */
[[nodiscard]] bool si_package_build_exe(const char* stub_exe_path, const char* sic_path,
                                        const char* out_exe_path, bool window_mode);

/* Checks whether the current executable contains embedded .sic bytecode and loads it */
[[nodiscard]] bool si_package_load_self(const char* argv0, SiChunk* out_chunk, bool* out_window_mode);

#endif /* SI_PACKAGE_H */
