#ifndef SI_ENGINE_RUNNER_H
#define SI_ENGINE_RUNNER_H

#include "si_common.h"

/* Launches the full 2D/3D OpenGL + Audio + Input + GLSL Shader engine window.
 * Pass embedded_chunk for packaged .exe builds, script_path for a .si file,
 * or both NULL to launch the built-in interactive 3D demo. */
int si_engine_run_window(const char* argv0, const char* script_path,
                         const SiChunk* embedded_chunk);

#endif /* SI_ENGINE_RUNNER_H */
