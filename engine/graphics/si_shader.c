#include "si_shader.h"
#include "si_gl_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool     active;
    uint16_t gen;
    GLuint   program;
} SiShaderSlot;

#define SI_SHD_MAKE(idx, gen) (((uint32_t)(gen) << 16) | ((uint32_t)(idx) + 1U))
#define SI_SHD_INDEX(h)       ((uint16_t)(((h) & 0xFFFFU) - 1U))
#define SI_SHD_GEN(h)         ((uint16_t)((h) >> 16))

static SiShaderSlot g_shader_pool[SI_MAX_SHADERS];

static const char* k_default_vert_glsl =
    "#version 120\n"
    "varying vec4 v_color;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_color = gl_Color;\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = ftransform();\n"
    "}\n";

static char* read_text_file(const char* path) {
    if (!path || !path[0]) return NULL;
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        return NULL;
    }
    char* buf = (char*)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static GLuint compile_stage(GLenum type, const char* src, const char* label) {
    GLuint s = si_glCreateShader(type);
    if (!s) return 0;
    si_glShaderSource(s, 1, &src, NULL);
    si_glCompileShader(s);
    GLint ok = 0;
    si_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        GLsizei len = 0;
        if (si_glGetShaderInfoLog) {
            si_glGetShaderInfoLog(s, (GLsizei)sizeof(log), &len, log);
            fprintf(stderr, "[SHADER ERROR] %s:\n%s\n", label ? label : "", log);
        }
        si_glDeleteShader(s);
        return 0;
    }
    return s;
}

void si_shader_init(void) {
    memset(g_shader_pool, 0, sizeof(g_shader_pool));
    for (int i = 0; i < SI_MAX_SHADERS; i++) g_shader_pool[i].gen = 1;
}

void si_shader_shutdown(void) {
    if (si_gl_has_shaders()) {
        si_glUseProgram(0);
    }
    for (int i = 0; i < SI_MAX_SHADERS; i++) {
        if (g_shader_pool[i].active) {
            if (si_gl_has_shaders() && g_shader_pool[i].program) {
                si_glDeleteProgram(g_shader_pool[i].program);
            }
            g_shader_pool[i].active = false;
            g_shader_pool[i].program = 0;
        }
    }
}

SiHandle si_shader_load(const char* vert_path, const char* frag_path) {
    if (!si_gl_has_shaders() || !frag_path || !frag_path[0]) return SI_HANDLE_NULL;

    char* frag_src = read_text_file(frag_path);
    if (!frag_src) return SI_HANDLE_NULL;

    char* vert_alloc = (vert_path && vert_path[0]) ? read_text_file(vert_path) : NULL;
    const char* vert_src = vert_alloc ? vert_alloc : k_default_vert_glsl;

    GLuint vs = compile_stage(GL_VERTEX_SHADER, vert_src, vert_path ? vert_path : "default.vert");
    GLuint fs = compile_stage(GL_FRAGMENT_SHADER, frag_src, frag_path);
    free(vert_alloc);
    free(frag_src);

    if (!vs || !fs) {
        if (vs) si_glDeleteShader(vs);
        if (fs) si_glDeleteShader(fs);
        return SI_HANDLE_NULL;
    }

    GLuint prog = si_glCreateProgram();
    si_glAttachShader(prog, vs);
    si_glAttachShader(prog, fs);
    si_glLinkProgram(prog);
    si_glDeleteShader(vs);
    si_glDeleteShader(fs);

    GLint linked = 0;
    si_glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        GLsizei len = 0;
        if (si_glGetProgramInfoLog) {
            si_glGetProgramInfoLog(prog, (GLsizei)sizeof(log), &len, log);
            fprintf(stderr, "[SHADER LINK ERROR]:\n%s\n", log);
        }
        si_glDeleteProgram(prog);
        return SI_HANDLE_NULL;
    }

    for (uint16_t i = 0; i < SI_MAX_SHADERS; i++) {
        if (!g_shader_pool[i].active) {
            g_shader_pool[i].active = true;
            g_shader_pool[i].program = prog;
            return SI_SHD_MAKE(i, g_shader_pool[i].gen);
        }
    }

    si_glDeleteProgram(prog);
    return SI_HANDLE_NULL;
}

void si_shader_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_SHD_INDEX(handle), gen = SI_SHD_GEN(handle);
    if (idx >= SI_MAX_SHADERS || !g_shader_pool[idx].active || g_shader_pool[idx].gen != gen) return;
    if (si_gl_has_shaders() && g_shader_pool[idx].program) {
        si_glDeleteProgram(g_shader_pool[idx].program);
    }
    g_shader_pool[idx].program = 0;
    g_shader_pool[idx].active = false;
    g_shader_pool[idx].gen++;
    if (g_shader_pool[idx].gen == 0) g_shader_pool[idx].gen = 1;
}

bool si_shader_is_valid(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return false;
    uint16_t idx = SI_SHD_INDEX(handle), gen = SI_SHD_GEN(handle);
    return idx < SI_MAX_SHADERS && g_shader_pool[idx].active && g_shader_pool[idx].gen == gen;
}

void si_shader_begin(SiHandle handle) {
    if (!si_gl_has_shaders() || !si_shader_is_valid(handle)) return;
    si_glUseProgram(g_shader_pool[SI_SHD_INDEX(handle)].program);
}

void si_shader_end(void) {
    if (!si_gl_has_shaders()) return;
    si_glUseProgram(0);
}

void si_shader_set_float(SiHandle handle, const char* uniform_name, float value) {
    if (!si_gl_has_shaders() || !si_shader_is_valid(handle) || !uniform_name) return;
    GLuint prog = g_shader_pool[SI_SHD_INDEX(handle)].program;
    GLint loc = si_glGetUniformLocation(prog, uniform_name);
    if (loc >= 0) {
        si_glUseProgram(prog);
        si_glUniform1f(loc, value);
    }
}

void si_shader_set_vec3(SiHandle handle, const char* uniform_name, SiVec3 value) {
    if (!si_gl_has_shaders() || !si_shader_is_valid(handle) || !uniform_name) return;
    GLuint prog = g_shader_pool[SI_SHD_INDEX(handle)].program;
    GLint loc = si_glGetUniformLocation(prog, uniform_name);
    if (loc >= 0) {
        si_glUseProgram(prog);
        si_glUniform3f(loc, value.x, value.y, value.z);
    }
}
