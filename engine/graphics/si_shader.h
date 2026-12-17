#ifndef SI_ENGINE_SHADER_H
#define SI_ENGINE_SHADER_H

#include "si_common.h"
#include <stdbool.h>

#define SI_MAX_SHADERS 32

void     si_shader_init(void);
void     si_shader_shutdown(void);

/* Loads & links a GLSL shader program from vertex/fragment file paths.
 * Passing "" or NULL for vert_path uses a built-in passthrough vertex shader. */
SiHandle si_shader_load(const char* vert_path, const char* frag_path);
void     si_shader_unload(SiHandle handle);
bool     si_shader_is_valid(SiHandle handle);

void     si_shader_begin(SiHandle handle);
void     si_shader_end(void);
void     si_shader_set_float(SiHandle handle, const char* uniform_name, float value);
void     si_shader_set_vec3(SiHandle handle, const char* uniform_name, SiVec3 value);

#endif /* SI_ENGINE_SHADER_H */
