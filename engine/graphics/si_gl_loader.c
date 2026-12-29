#include "si_gl_loader.h"
#include <string.h>

PFNGLGENBUFFERSPROC              si_glGenBuffers         = NULL;
PFNGLBINDBUFFERPROC              si_glBindBuffer         = NULL;
PFNGLBUFFERDATAPROC              si_glBufferData         = NULL;
PFNGLBUFFERSUBDATAPROC           si_glBufferSubData      = NULL;
PFNGLDELETEBUFFERSPROC           si_glDeleteBuffers      = NULL;

PFNGLCREATESHADERPROC            si_glCreateShader       = NULL;
PFNGLSHADERSOURCEPROC            si_glShaderSource       = NULL;
PFNGLCOMPILESHADERPROC           si_glCompileShader      = NULL;
PFNGLGETSHADERIVPROC             si_glGetShaderiv        = NULL;
PFNGLGETSHADERINFOLOGPROC        si_glGetShaderInfoLog   = NULL;
PFNGLDELETESHADERPROC            si_glDeleteShader       = NULL;

PFNGLCREATEPROGRAMPROC           si_glCreateProgram      = NULL;
PFNGLATTACHSHADERPROC            si_glAttachShader       = NULL;
PFNGLLINKPROGRAMPROC             si_glLinkProgram        = NULL;
PFNGLGETPROGRAMIVPROC            si_glGetProgramiv       = NULL;
PFNGLGETPROGRAMINFOLOGPROC       si_glGetProgramInfoLog  = NULL;
PFNGLUSEPROGRAMPROC              si_glUseProgram         = NULL;
PFNGLDELETEPROGRAMPROC           si_glDeleteProgram      = NULL;

PFNGLGETUNIFORMLOCATIONPROC      si_glGetUniformLocation = NULL;
PFNGLUNIFORM1FPROC               si_glUniform1f          = NULL;
PFNGLUNIFORM1IPROC               si_glUniform1i          = NULL;
PFNGLUNIFORM3FPROC               si_glUniform3f          = NULL;
PFNGLUNIFORM4FPROC               si_glUniform4f          = NULL;
PFNGLUNIFORMMATRIX4FVPROC        si_glUniformMatrix4fv   = NULL;

PFNGLGETATTRIBLOCATIONPROC       si_glGetAttribLocation        = NULL;
PFNGLENABLEVERTEXATTRIBARRAYPROC si_glEnableVertexAttribArray  = NULL;
PFNGLDISABLEVERTEXATTRIBARRAYPROC si_glDisableVertexAttribArray = NULL;
PFNGLVERTEXATTRIBPOINTERPROC     si_glVertexAttribPointer      = NULL;

PFNGLGENFRAMEBUFFERSPROC         si_glGenFramebuffers          = NULL;
PFNGLBINDFRAMEBUFFERPROC         si_glBindFramebuffer          = NULL;
PFNGLFRAMEBUFFERTEXTURE2DPROC    si_glFramebufferTexture2D     = NULL;
PFNGLCHECKFRAMEBUFFERSTATUSPROC  si_glCheckFramebufferStatus   = NULL;
PFNGLDELETEFRAMEBUFFERSPROC      si_glDeleteFramebuffers       = NULL;
PFNGLACTIVETEXTUREPROC           si_glActiveTexture            = NULL;

static bool g_has_vbos         = false;
static bool g_has_shaders      = false;
static bool g_has_gpu_skinning = false;
static bool g_has_fbo          = false;

#define SI_LOAD_GL(dst, name)                                     \
    do {                                                          \
        PROC p_ = wglGetProcAddress(name);                        \
        if (p_) memcpy(&(dst), &p_, sizeof(dst));                 \
        else    (dst) = NULL;                                     \
    } while (0)

void si_gl_load_extensions(void) {
    SI_LOAD_GL(si_glGenBuffers,          "glGenBuffers");
    SI_LOAD_GL(si_glBindBuffer,          "glBindBuffer");
    SI_LOAD_GL(si_glBufferData,          "glBufferData");
    SI_LOAD_GL(si_glBufferSubData,       "glBufferSubData");
    SI_LOAD_GL(si_glDeleteBuffers,       "glDeleteBuffers");

    SI_LOAD_GL(si_glCreateShader,        "glCreateShader");
    SI_LOAD_GL(si_glShaderSource,        "glShaderSource");
    SI_LOAD_GL(si_glCompileShader,       "glCompileShader");
    SI_LOAD_GL(si_glGetShaderiv,         "glGetShaderiv");
    SI_LOAD_GL(si_glGetShaderInfoLog,    "glGetShaderInfoLog");
    SI_LOAD_GL(si_glDeleteShader,        "glDeleteShader");

    SI_LOAD_GL(si_glCreateProgram,       "glCreateProgram");
    SI_LOAD_GL(si_glAttachShader,        "glAttachShader");
    SI_LOAD_GL(si_glLinkProgram,         "glLinkProgram");
    SI_LOAD_GL(si_glGetProgramiv,        "glGetProgramiv");
    SI_LOAD_GL(si_glGetProgramInfoLog,   "glGetProgramInfoLog");
    SI_LOAD_GL(si_glUseProgram,          "glUseProgram");
    SI_LOAD_GL(si_glDeleteProgram,       "glDeleteProgram");

    SI_LOAD_GL(si_glGetUniformLocation,  "glGetUniformLocation");
    SI_LOAD_GL(si_glUniform1f,           "glUniform1f");
    SI_LOAD_GL(si_glUniform1i,           "glUniform1i");
    SI_LOAD_GL(si_glUniform3f,           "glUniform3f");
    SI_LOAD_GL(si_glUniform4f,           "glUniform4f");
    SI_LOAD_GL(si_glUniformMatrix4fv,    "glUniformMatrix4fv");

    SI_LOAD_GL(si_glGetAttribLocation,        "glGetAttribLocation");
    SI_LOAD_GL(si_glEnableVertexAttribArray,  "glEnableVertexAttribArray");
    SI_LOAD_GL(si_glDisableVertexAttribArray, "glDisableVertexAttribArray");
    SI_LOAD_GL(si_glVertexAttribPointer,      "glVertexAttribPointer");

    SI_LOAD_GL(si_glGenFramebuffers,          "glGenFramebuffers");
    SI_LOAD_GL(si_glBindFramebuffer,          "glBindFramebuffer");
    SI_LOAD_GL(si_glFramebufferTexture2D,     "glFramebufferTexture2D");
    SI_LOAD_GL(si_glCheckFramebufferStatus,   "glCheckFramebufferStatus");
    SI_LOAD_GL(si_glDeleteFramebuffers,       "glDeleteFramebuffers");
    SI_LOAD_GL(si_glActiveTexture,            "glActiveTexture");

    g_has_vbos = (si_glGenBuffers && si_glBindBuffer &&
                  si_glBufferData && si_glDeleteBuffers);

    g_has_shaders = (si_glCreateShader && si_glShaderSource &&
                     si_glCompileShader && si_glGetShaderiv &&
                     si_glDeleteShader && si_glCreateProgram &&
                     si_glAttachShader && si_glLinkProgram &&
                     si_glGetProgramiv && si_glUseProgram &&
                     si_glDeleteProgram && si_glGetUniformLocation &&
                     si_glUniform1f && si_glUniform3f);

    g_has_gpu_skinning = (g_has_vbos && g_has_shaders &&
                          si_glUniform1i && si_glUniform4f && si_glUniformMatrix4fv &&
                          si_glGetAttribLocation && si_glEnableVertexAttribArray &&
                          si_glDisableVertexAttribArray && si_glVertexAttribPointer);

    g_has_fbo = (si_glGenFramebuffers && si_glBindFramebuffer &&
                 si_glFramebufferTexture2D && si_glCheckFramebufferStatus &&
                 si_glDeleteFramebuffers && si_glActiveTexture);
}

bool si_gl_has_vbos(void) {
    return g_has_vbos;
}

bool si_gl_has_shaders(void) {
    return g_has_shaders;
}

bool si_gl_has_gpu_skinning(void) {
    return g_has_gpu_skinning;
}

bool si_gl_has_fbo(void) {
    return g_has_fbo;
}
