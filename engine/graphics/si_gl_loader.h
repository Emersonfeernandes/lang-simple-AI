#ifndef SI_ENGINE_GL_LOADER_H
#define SI_ENGINE_GL_LOADER_H

#include "../core/si_platform_internal.h"
#include "third_party/SDL_opengl_glext.h"
#include <stdbool.h>

/* Buffer objects (VBO / EBO) */
extern PFNGLGENBUFFERSPROC              si_glGenBuffers;
extern PFNGLBINDBUFFERPROC              si_glBindBuffer;
extern PFNGLBUFFERDATAPROC              si_glBufferData;
extern PFNGLBUFFERSUBDATAPROC           si_glBufferSubData;
extern PFNGLDELETEBUFFERSPROC           si_glDeleteBuffers;

/* GLSL Shaders & Uniforms */
extern PFNGLCREATESHADERPROC            si_glCreateShader;
extern PFNGLSHADERSOURCEPROC            si_glShaderSource;
extern PFNGLCOMPILESHADERPROC           si_glCompileShader;
extern PFNGLGETSHADERIVPROC             si_glGetShaderiv;
extern PFNGLGETSHADERINFOLOGPROC        si_glGetShaderInfoLog;
extern PFNGLDELETESHADERPROC            si_glDeleteShader;

extern PFNGLCREATEPROGRAMPROC           si_glCreateProgram;
extern PFNGLATTACHSHADERPROC            si_glAttachShader;
extern PFNGLLINKPROGRAMPROC             si_glLinkProgram;
extern PFNGLGETPROGRAMIVPROC            si_glGetProgramiv;
extern PFNGLGETPROGRAMINFOLOGPROC       si_glGetProgramInfoLog;
extern PFNGLUSEPROGRAMPROC              si_glUseProgram;
extern PFNGLDELETEPROGRAMPROC           si_glDeleteProgram;

extern PFNGLGETUNIFORMLOCATIONPROC      si_glGetUniformLocation;
extern PFNGLUNIFORM1FPROC               si_glUniform1f;
extern PFNGLUNIFORM1IPROC               si_glUniform1i;
extern PFNGLUNIFORM3FPROC               si_glUniform3f;
extern PFNGLUNIFORM4FPROC               si_glUniform4f;
extern PFNGLUNIFORMMATRIX4FVPROC        si_glUniformMatrix4fv;

/* Vertex Attributes (for GLSL GPU Skinning) */
extern PFNGLGETATTRIBLOCATIONPROC       si_glGetAttribLocation;
extern PFNGLENABLEVERTEXATTRIBARRAYPROC si_glEnableVertexAttribArray;
extern PFNGLDISABLEVERTEXATTRIBARRAYPROC si_glDisableVertexAttribArray;
extern PFNGLVERTEXATTRIBPOINTERPROC     si_glVertexAttribPointer;

/* Framebuffer Objects & Multitexture (for Dynamic Shadow Mapping) */
extern PFNGLGENFRAMEBUFFERSPROC         si_glGenFramebuffers;
extern PFNGLBINDFRAMEBUFFERPROC         si_glBindFramebuffer;
extern PFNGLFRAMEBUFFERTEXTURE2DPROC    si_glFramebufferTexture2D;
extern PFNGLCHECKFRAMEBUFFERSTATUSPROC  si_glCheckFramebufferStatus;
extern PFNGLDELETEFRAMEBUFFERSPROC      si_glDeleteFramebuffers;
extern PFNGLACTIVETEXTUREPROC           si_glActiveTexture;

/* Loads modern OpenGL entry points via wglGetProcAddress after context creation. */
void si_gl_load_extensions(void);
bool si_gl_has_vbos(void);
bool si_gl_has_shaders(void);
bool si_gl_has_gpu_skinning(void);
bool si_gl_has_fbo(void);

#endif /* SI_ENGINE_GL_LOADER_H */
