#include "si_renderer3d.h"
#include "si_vfs.h"
#include "../core/si_platform_internal.h"
#include "../graphics/si_gl_loader.h"
#include "../resources/si_resources_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SI_MAX_3D_CMDS   256
#define SI_MAX_SCENE_OV  128

typedef struct {
    char   name[64];
    SiVec3 dpos;
    float  drot;
    SiVec3 rot_axis;
    SiVec3 scale_mul;
} SiSceneOverride;

static SiDraw3DCmd     g_cmd3d_queue[SI_MAX_3D_CMDS];
static int             g_cmd3d_count = 0;

static SiSceneOverride g_scene_ov[SI_MAX_SCENE_OV];
static int             g_scene_ov_count = 0;
static bool            g_scene_ov_has_light = false;
static SiVec3          g_scene_ov_light_dir = { 0.4f, 0.9f, 0.5f };

/* Per-frame occurrence tracker so duplicate models (cone, cone_2...) match deterministically */
static char g_frame_names[SI_MAX_3D_CMDS][64];
static int  g_frame_name_count = 0;

void si_scene_layout_clear(void) {
    g_scene_ov_count = 0;
    g_scene_ov_has_light = false;
}

bool si_scene_layout_get_light(SiVec3* out_dir) {
    if (!g_scene_ov_has_light) return false;
    if (out_dir) *out_dir = g_scene_ov_light_dir;
    return true;
}

bool si_scene_layout_find_obj(const char* name, SiVec3* out_dpos, float* out_drot,
                              SiVec3* out_rot_axis, SiVec3* out_scale_mul) {
    if (!name || !name[0]) return false;
    for (int i = 0; i < g_scene_ov_count; i++) {
        if (strcmp(g_scene_ov[i].name, name) == 0) {
            if (out_dpos)      *out_dpos      = g_scene_ov[i].dpos;
            if (out_drot)      *out_drot      = g_scene_ov[i].drot;
            if (out_rot_axis)  *out_rot_axis  = g_scene_ov[i].rot_axis;
            if (out_scale_mul) *out_scale_mul = g_scene_ov[i].scale_mul;
            return true;
        }
    }
    return false;
}

static bool try_parse_siscene_file(const char* path) {
    if (!path || !path[0]) return false;
    size_t sz = 0;
    unsigned char* raw = si_vfs_read_file(path, &sz);
    if (!raw || sz == 0) { free(raw); return false; }

    char* buf = (char*)malloc(sz + 1);
    if (!buf) { free(raw); return false; }
    memcpy(buf, raw, sz);
    buf[sz] = '\0';
    free(raw);

    si_scene_layout_clear();
    char* p = buf;
    while (*p) {
        char* line = p;
        while (*p && *p != '\n') p++;
        if (*p == '\n') *p++ = '\0';
        if (line[0] == '#' || line[0] == '\0' || line[0] == '\r') continue;

        if (strncmp(line, "light ", 6) == 0) {
            float lx = 0, ly = 1, lz = 0;
            if (sscanf(line + 6, "%f %f %f", &lx, &ly, &lz) == 3) {
                g_scene_ov_light_dir = (SiVec3){ lx, ly, lz };
                g_scene_ov_has_light = true;
            }
        } else if (strncmp(line, "obj ", 4) == 0 && g_scene_ov_count < SI_MAX_SCENE_OV) {
            char name[64];
            float px, py, pz, ax, ay, az, rot, sx, sy, sz_v;
            float dpx = 0, dpy = 0, dpz = 0, drot = 0, msx = 1, msy = 1, msz = 1;
            int n = sscanf(line + 4,
                           "%63s %f %f %f %f %f %f %f %f %f %f | %f %f %f %f %f %f %f",
                           name, &px, &py, &pz, &ax, &ay, &az, &rot, &sx, &sy, &sz_v,
                           &dpx, &dpy, &dpz, &drot, &msx, &msy, &msz);
            if (n >= 18) {
                SiSceneOverride* ov = &g_scene_ov[g_scene_ov_count++];
                snprintf(ov->name, sizeof(ov->name), "%s", name);
                ov->dpos      = (SiVec3){ dpx, dpy, dpz };
                ov->drot      = drot;
                ov->rot_axis  = (SiVec3){ ax, ay, az };
                ov->scale_mul = (SiVec3){ msx, msy, msz };
            }
        }
    }

    free(buf);
    if (g_scene_ov_count > 0 || g_scene_ov_has_light) {
        printf("[Scene] Layout carregado automaticamente: '%s' (%d objetos)\n", path, g_scene_ov_count);
        return true;
    }
    return false;
}

bool si_scene_layout_load(const char* path_hint) {
    if (!path_hint || !path_hint[0]) return false;

    /* 1. Try direct <path_without_ext>.siscene */
    char cand[600];
    const char* dot = strrchr(path_hint, '.');
    if (dot && (strcmp(dot, ".si") == 0 || strcmp(dot, ".SI") == 0 ||
                strcmp(dot, ".exe") == 0 || strcmp(dot, ".EXE") == 0)) {
        size_t blen = (size_t)(dot - path_hint);
        snprintf(cand, sizeof(cand), "%.*s.siscene", (int)blen, path_hint);
    } else if (dot && strcmp(dot, ".siscene") == 0) {
        snprintf(cand, sizeof(cand), "%s", path_hint);
    } else {
        snprintf(cand, sizeof(cand), "%s.siscene", path_hint);
    }
    if (try_parse_siscene_file(cand)) return true;

    /* 2. Try sibling main.siscene next to script/exe */
    const char* sep = nullptr;
    for (const char* p = path_hint; *p; p++) {
        if (*p == '/' || *p == '\\') sep = p;
    }
    if (sep) {
        snprintf(cand, sizeof(cand), "%.*s/main.siscene", (int)(sep - path_hint), path_hint);
        if (try_parse_siscene_file(cand)) return true;
    }

    /* 3. Try inside assets.sipak VFS */
    if (try_parse_siscene_file("assets/main.siscene")) return true;
    return false;
}

int si_renderer3d_get_queue(SiDraw3DCmd* out_buf, int max_count) {
    if (!out_buf || max_count <= 0) return 0;
    int n = g_cmd3d_count < max_count ? g_cmd3d_count : max_count;
    if (n > 0) memcpy(out_buf, g_cmd3d_queue, (size_t)n * sizeof(SiDraw3DCmd));
    return n;
}

/* Static scratch matrices for zero-malloc bone hierarchy */
static float g_world_mats[SI_MAX_BONES][16];

/* Built-in GLSL 1.20 GPU Skinning Shader (zero CPU vertex loop when supported!) */
static bool   g_skin_shader_tried = false;
static GLuint g_skin_prog         = 0;
static GLint  g_skin_loc_bones    = -1;
static GLint  g_skin_loc_tex      = -1;
static GLint  g_skin_loc_use_tex  = -1;
static GLint  g_skin_loc_tint     = -1;
static GLint  g_skin_loc_light    = -1;
static GLint  g_skin_attr_joints  = -1;
static GLint  g_skin_attr_weights = -1;

static const char* k_skin_vert_src =
    "#version 120\n"
    "uniform mat4 u_bones[96];\n"
    "attribute vec4 a_joints;\n"
    "attribute vec4 a_weights;\n"
    "varying vec2 v_uv;\n"
    "varying vec3 v_normal;\n"
    "void main() {\n"
    "    int i0 = int(a_joints.x);\n"
    "    int i1 = int(a_joints.y);\n"
    "    int i2 = int(a_joints.z);\n"
    "    int i3 = int(a_joints.w);\n"
    "    float wsum = a_weights.x + a_weights.y + a_weights.z + a_weights.w;\n"
    "    mat4 skin = mat4(1.0);\n"
    "    if (wsum > 0.0001) {\n"
    "        skin = u_bones[i0] * a_weights.x\n"
    "             + u_bones[i1] * a_weights.y\n"
    "             + u_bones[i2] * a_weights.z\n"
    "             + u_bones[i3] * a_weights.w;\n"
    "    }\n"
    "    vec4 pos = skin * gl_Vertex;\n"
    "    v_normal = normalize(gl_NormalMatrix * (mat3(skin) * gl_Normal));\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * pos;\n"
    "}\n";

static const char* k_skin_frag_src =
    "#version 120\n"
    "uniform sampler2D u_tex;\n"
    "uniform int u_use_tex;\n"
    "uniform vec4 u_tint;\n"
    "uniform vec3 u_light_dir;\n"
    "varying vec2 v_uv;\n"
    "varying vec3 v_normal;\n"
    "void main() {\n"
    "    vec4 base = u_tint;\n"
    "    if (u_use_tex != 0) {\n"
    "        base *= texture2D(u_tex, v_uv);\n"
    "    }\n"
    "    float ndotl = max(dot(normalize(v_normal), normalize(u_light_dir)), 0.0);\n"
    "    vec3 lit = base.rgb * (0.45 + 0.65 * ndotl);\n"
    "    gl_FragColor = vec4(lit, base.a);\n"
    "}\n";

static bool ensure_gpu_skin_shader(void) {
    if (g_skin_shader_tried) return g_skin_prog != 0;
    g_skin_shader_tried = true;
    if (!si_gl_has_gpu_skinning()) return false;

    GLuint vs = si_glCreateShader(GL_VERTEX_SHADER);
    si_glShaderSource(vs, 1, &k_skin_vert_src, nullptr);
    si_glCompileShader(vs);
    GLint ok_vs = 0;
    si_glGetShaderiv(vs, GL_COMPILE_STATUS, &ok_vs);

    GLuint fs = si_glCreateShader(GL_FRAGMENT_SHADER);
    si_glShaderSource(fs, 1, &k_skin_frag_src, nullptr);
    si_glCompileShader(fs);
    GLint ok_fs = 0;
    si_glGetShaderiv(fs, GL_COMPILE_STATUS, &ok_fs);

    if (!ok_vs || !ok_fs) {
        si_glDeleteShader(vs);
        si_glDeleteShader(fs);
        return false;
    }

    GLuint prog = si_glCreateProgram();
    si_glAttachShader(prog, vs);
    si_glAttachShader(prog, fs);
    si_glLinkProgram(prog);
    GLint ok_link = 0;
    si_glGetProgramiv(prog, GL_LINK_STATUS, &ok_link);
    si_glDeleteShader(vs);
    si_glDeleteShader(fs);

    if (!ok_link) {
        si_glDeleteProgram(prog);
        return false;
    }

    g_skin_prog         = prog;
    g_skin_loc_bones    = si_glGetUniformLocation(prog, "u_bones");
    g_skin_loc_tex      = si_glGetUniformLocation(prog, "u_tex");
    g_skin_loc_use_tex  = si_glGetUniformLocation(prog, "u_use_tex");
    g_skin_loc_tint     = si_glGetUniformLocation(prog, "u_tint");
    g_skin_loc_light    = si_glGetUniformLocation(prog, "u_light_dir");
    g_skin_attr_joints  = si_glGetAttribLocation(prog, "a_joints");
    g_skin_attr_weights = si_glGetAttribLocation(prog, "a_weights");

    if (g_skin_loc_bones < 0 || g_skin_attr_joints < 0 || g_skin_attr_weights < 0) {
        si_glDeleteProgram(prog);
        g_skin_prog = 0;
        return false;
    }
    return true;
}

/* 3D Frustum Culling planes (6 normalized Gribb-Hartmann planes: a,b,c,d) */
static float g_frustum[6][4];
static bool  g_frustum_valid = false;

/* Dynamic Shadow Map (2048x2048 Depth FBO + PCF 3x3 Ground Receiver Shader) */
#define SI_SHADOW_MAP_SIZE 2048
static bool   g_shadow_tried   = false;
static GLuint g_shadow_fbo     = 0;
static GLuint g_shadow_tex     = 0;
static GLuint g_shadow_gnd_prog = 0;
static GLint  g_shadow_loc_lvp = -1;
static GLint  g_shadow_loc_map = -1;
static float  g_light_vp[16];
static bool   g_shadow_pass_ok = false;

static const char* k_gnd_shadow_vs =
    "#version 120\n"
    "uniform mat4 u_light_vp;\n"
    "varying vec4 v_light_pos;\n"
    "void main() {\n"
    "    v_light_pos = u_light_vp * gl_Vertex;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* k_gnd_shadow_fs =
    "#version 120\n"
    "uniform sampler2D u_shadow_map;\n"
    "varying vec4 v_light_pos;\n"
    "void main() {\n"
    "    vec3 p = (v_light_pos.xyz / v_light_pos.w) * 0.5 + 0.5;\n"
    "    if (p.x < 0.01 || p.x > 0.99 || p.y < 0.01 || p.y > 0.99 || p.z > 0.999) discard;\n"
    "    float texel = 1.0 / 2048.0;\n"
    "    float occ = 0.0;\n"
    "    for (int x = -1; x <= 1; x++) {\n"
    "        for (int y = -1; y <= 1; y++) {\n"
    "            float d = texture2D(u_shadow_map, p.xy + vec2(float(x), float(y)) * texel).r;\n"
    "            if (p.z - 0.0025 > d) occ += 1.0;\n"
    "        }\n"
    "    }\n"
    "    occ /= 9.0;\n"
    "    if (occ <= 0.01) discard;\n"
    "    gl_FragColor = vec4(0.05, 0.06, 0.09, occ * 0.38);\n"
    "}\n";

static bool ensure_shadow_resources(void) {
    if (g_shadow_tried) return g_shadow_fbo != 0 && g_shadow_gnd_prog != 0;
    g_shadow_tried = true;
    if (!si_gl_has_fbo() || !si_gl_has_shaders() || !si_glUniformMatrix4fv || !si_glUniform1i) {
        return false;
    }

    glGenTextures(1, &g_shadow_tex);
    glBindTexture(GL_TEXTURE_2D, g_shadow_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SI_SHADOW_MAP_SIZE, SI_SHADOW_MAP_SIZE,
                 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    si_glGenFramebuffers(1, &g_shadow_fbo);
    si_glBindFramebuffer(GL_FRAMEBUFFER, g_shadow_fbo);
    si_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g_shadow_tex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    GLenum st = si_glCheckFramebufferStatus(GL_FRAMEBUFFER);
    si_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (st != GL_FRAMEBUFFER_COMPLETE) {
        si_glDeleteFramebuffers(1, &g_shadow_fbo);
        glDeleteTextures(1, &g_shadow_tex);
        g_shadow_fbo = 0;
        g_shadow_tex = 0;
        return false;
    }

    GLuint vs = si_glCreateShader(GL_VERTEX_SHADER);
    si_glShaderSource(vs, 1, &k_gnd_shadow_vs, nullptr);
    si_glCompileShader(vs);
    GLint ok_vs = 0; si_glGetShaderiv(vs, GL_COMPILE_STATUS, &ok_vs);

    GLuint fs = si_glCreateShader(GL_FRAGMENT_SHADER);
    si_glShaderSource(fs, 1, &k_gnd_shadow_fs, nullptr);
    si_glCompileShader(fs);
    GLint ok_fs = 0; si_glGetShaderiv(fs, GL_COMPILE_STATUS, &ok_fs);

    if (!ok_vs || !ok_fs) {
        si_glDeleteShader(vs);
        si_glDeleteShader(fs);
        return false;
    }

    GLuint prog = si_glCreateProgram();
    si_glAttachShader(prog, vs);
    si_glAttachShader(prog, fs);
    si_glLinkProgram(prog);
    GLint ok_link = 0; si_glGetProgramiv(prog, GL_LINK_STATUS, &ok_link);
    si_glDeleteShader(vs);
    si_glDeleteShader(fs);
    if (!ok_link) {
        si_glDeleteProgram(prog);
        return false;
    }

    g_shadow_gnd_prog = prog;
    g_shadow_loc_lvp  = si_glGetUniformLocation(prog, "u_light_vp");
    g_shadow_loc_map  = si_glGetUniformLocation(prog, "u_shadow_map");
    return g_shadow_loc_lvp >= 0 && g_shadow_loc_map >= 0;
}

static void make_ortho_mat(float m[16], float l, float r, float b, float t, float n, float f) {
    memset(m, 0, 16 * sizeof(float));
    m[0]  =  2.0f / (r - l);
    m[5]  =  2.0f / (t - b);
    m[10] = -2.0f / (f - n);
    m[12] = -(r + l) / (r - l);
    m[13] = -(t + b) / (t - b);
    m[14] = -(f + n) / (f - n);
    m[15] =  1.0f;
}

static void make_light_look_at(float m[16], SiVec3 eye, SiVec3 target) {
    SiVec3 up = { 0.0f, 1.0f, 0.0f };
    float fx = target.x - eye.x, fy = target.y - eye.y, fz = target.z - eye.z;
    float fl = sqrtf(fx * fx + fy * fy + fz * fz);
    if (fl < 1e-6f) { fx = 0; fy = -1; fz = 0; fl = 1; }
    fx /= fl; fy /= fl; fz /= fl;
    if (fabsf(fy) > 0.98f) up = (SiVec3){ 0.0f, 0.0f, 1.0f };

    float sx = fy * up.z - fz * up.y;
    float sy = fz * up.x - fx * up.z;
    float sz = fx * up.y - fy * up.x;
    float sl = sqrtf(sx * sx + sy * sy + sz * sz);
    if (sl < 1e-6f) { sx = 1; sy = 0; sz = 0; sl = 1; }
    sx /= sl; sy /= sl; sz /= sl;

    float ux = sy * fz - sz * fy;
    float uy = sz * fx - sx * fz;
    float uz = sx * fy - sy * fx;

    m[0] = sx;  m[4] = sy;  m[8]  = sz;  m[12] = -(sx * eye.x + sy * eye.y + sz * eye.z);
    m[1] = ux;  m[5] = uy;  m[9]  = uz;  m[13] = -(ux * eye.x + uy * eye.y + uz * eye.z);
    m[2] = -fx; m[6] = -fy; m[10] = -fz; m[14] =  (fx * eye.x + fy * eye.y + fz * eye.z);
    m[3] = 0;   m[7] = 0;   m[11] = 0;   m[15] = 1.0f;
}

void si_renderer3d_set_frustum(const float vp[16]) {
    if (!vp) { g_frustum_valid = false; return; }
    /* Gribb-Hartmann frustum plane extraction (column-major vp) */
    const float rows[4][4] = {
        { vp[0], vp[4], vp[8],  vp[12] },
        { vp[1], vp[5], vp[9],  vp[13] },
        { vp[2], vp[6], vp[10], vp[14] },
        { vp[3], vp[7], vp[11], vp[15] }
    };
    for (int i = 0; i < 4; i++) {
        g_frustum[0][i] = rows[3][i] + rows[0][i]; /* Left */
        g_frustum[1][i] = rows[3][i] - rows[0][i]; /* Right */
        g_frustum[2][i] = rows[3][i] + rows[1][i]; /* Bottom */
        g_frustum[3][i] = rows[3][i] - rows[1][i]; /* Top */
        g_frustum[4][i] = rows[3][i] + rows[2][i]; /* Near */
        g_frustum[5][i] = rows[3][i] - rows[2][i]; /* Far */
    }
    for (int p = 0; p < 6; p++) {
        float len = sqrtf(g_frustum[p][0] * g_frustum[p][0] +
                          g_frustum[p][1] * g_frustum[p][1] +
                          g_frustum[p][2] * g_frustum[p][2]);
        if (len > 1e-6f) {
            g_frustum[p][0] /= len;
            g_frustum[p][1] /= len;
            g_frustum[p][2] /= len;
            g_frustum[p][3] /= len;
        }
    }
    g_frustum_valid = true;
}

static bool frustum_sphere_visible(SiVec3 center, float radius) {
    if (!g_frustum_valid) return true;
    for (int p = 0; p < 6; p++) {
        float dist = g_frustum[p][0] * center.x +
                     g_frustum[p][1] * center.y +
                     g_frustum[p][2] * center.z +
                     g_frustum[p][3];
        if (dist < -radius) return false;
    }
    return true;
}

void si_renderer3d_begin_queue(void) {
    g_cmd3d_count = 0;
    g_frame_name_count = 0;
    g_shadow_pass_ok = false;
}

static void mat4_mul(float out[16], const float a[16], const float b[16]) {
    /* Column-major 4x4 matrix multiply: out = a * b */
    float r[16];
    for (int c = 0; c < 4; c++) {
        for (int row = 0; row < 4; row++) {
            r[c * 4 + row] =
                a[0 * 4 + row] * b[c * 4 + 0] +
                a[1 * 4 + row] * b[c * 4 + 1] +
                a[2 * 4 + row] * b[c * 4 + 2] +
                a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    memcpy(out, r, sizeof(r));
}

static void mat4_from_trs(float m[16], const float t[3], const float r[4], const float s[3]) {
    float x = r[0], y = r[1], z = r[2], w = r[3];
    float len = sqrtf(x * x + y * y + z * z + w * w);
    if (len > 1e-6f) { x /= len; y /= len; z /= len; w /= len; }
    else             { x = 0; y = 0; z = 0; w = 1; }

    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    m[0]  = (1.0f - 2.0f * (yy + zz)) * s[0];
    m[1]  = (2.0f * (xy + wz))        * s[0];
    m[2]  = (2.0f * (xz - wy))        * s[0];
    m[3]  = 0.0f;

    m[4]  = (2.0f * (xy - wz))        * s[1];
    m[5]  = (1.0f - 2.0f * (xx + zz)) * s[1];
    m[6]  = (2.0f * (yz + wx))        * s[1];
    m[7]  = 0.0f;

    m[8]  = (2.0f * (xz + wy))        * s[2];
    m[9]  = (2.0f * (yz - wx))        * s[2];
    m[10] = (1.0f - 2.0f * (xx + yy)) * s[2];
    m[11] = 0.0f;

    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    m[15] = 1.0f;
}

static void draw_model_mesh(const SiModelData* m, SiColor tint) {
    if (!m || m->index_count <= 0) return;

    bool use_vbo = (si_gl_has_vbos() && m->vbo_pos && m->ebo_idx);
    bool use_gpu_skin = (m->has_skin && m->skin_ready && use_vbo &&
                         m->vbo_joints && m->vbo_weights && ensure_gpu_skin_shader());
    const float* cpu_pos = (m->has_skin && m->skinned_pos) ? m->skinned_pos : m->positions;

    if (use_gpu_skin) {
        si_glUseProgram(g_skin_prog);
        int bcnt = m->bone_count > 0 ? m->bone_count : 1;
        if (bcnt > SI_MAX_BONES) bcnt = SI_MAX_BONES;
        si_glUniformMatrix4fv(g_skin_loc_bones, bcnt, GL_FALSE, m->skin_mats);
        if (g_skin_loc_tex >= 0) si_glUniform1i(g_skin_loc_tex, 0);
        if (g_skin_loc_light >= 0) si_glUniform3f(g_skin_loc_light, 0.4f, 0.9f, 0.5f);

        si_glEnableVertexAttribArray((GLuint)g_skin_attr_joints);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_joints);
        si_glVertexAttribPointer((GLuint)g_skin_attr_joints, 4, GL_FLOAT, GL_FALSE, 0, (const void*)0);

        si_glEnableVertexAttribArray((GLuint)g_skin_attr_weights);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_weights);
        si_glVertexAttribPointer((GLuint)g_skin_attr_weights, 4, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    }

    glEnableClientState(GL_VERTEX_ARRAY);
    if (use_vbo) {
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_pos);
        glVertexPointer(3, GL_FLOAT, 0, (const void*)0);
    } else {
        glVertexPointer(3, GL_FLOAT, 0, cpu_pos);
    }

    if (m->normals) {
        glEnableClientState(GL_NORMAL_ARRAY);
        if (use_vbo && m->vbo_nrm) {
            si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_nrm);
            glNormalPointer(GL_FLOAT, 0, (const void*)0);
        } else {
            glNormalPointer(GL_FLOAT, 0, m->normals);
        }
    }

    if (m->texcoords) {
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        if (use_vbo && m->vbo_uv) {
            si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_uv);
            glTexCoordPointer(2, GL_FLOAT, 0, (const void*)0);
        } else {
            glTexCoordPointer(2, GL_FLOAT, 0, m->texcoords);
        }
    }

    if (use_vbo) {
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ebo_idx);
    }

    /* Draw each material submesh with its own PBR base-color texture & tint */
    if (m->submesh_count > 0) {
        for (int s = 0; s < m->submesh_count; s++) {
            const SiSubMesh* sm = &m->submeshes[s];
            if (sm->index_count <= 0) continue;

            float cr = tint.r * sm->base_color.r;
            float cg = tint.g * sm->base_color.g;
            float cb = tint.b * sm->base_color.b;
            float ca = tint.a * sm->base_color.a;

            if (use_gpu_skin) {
                if (g_skin_loc_tint >= 0) si_glUniform4f(g_skin_loc_tint, cr, cg, cb, ca);
                if (g_skin_loc_use_tex >= 0) si_glUniform1i(g_skin_loc_use_tex, sm->gl_tex ? 1 : 0);
            } else {
                glColor4f(cr, cg, cb, ca);
            }

            if (sm->gl_tex) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, sm->gl_tex);
            } else {
                glDisable(GL_TEXTURE_2D);
            }

            if (use_vbo) {
                const uintptr_t byte_off = (uintptr_t)sm->index_offset * sizeof(uint32_t);
                glDrawElements(GL_TRIANGLES, sm->index_count, GL_UNSIGNED_INT, (const void*)byte_off);
            } else {
                glDrawElements(GL_TRIANGLES, sm->index_count, GL_UNSIGNED_INT, m->indices + sm->index_offset);
            }
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    } else {
        if (use_gpu_skin) {
            if (g_skin_loc_tint >= 0) si_glUniform4f(g_skin_loc_tint, tint.r, tint.g, tint.b, tint.a);
            if (g_skin_loc_use_tex >= 0) si_glUniform1i(g_skin_loc_use_tex, 0);
        } else {
            glColor4f(tint.r, tint.g, tint.b, tint.a);
        }
        if (use_vbo) {
            glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, (const void*)0);
        } else {
            glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, m->indices);
        }
    }

    if (use_gpu_skin) {
        si_glDisableVertexAttribArray((GLuint)g_skin_attr_joints);
        si_glDisableVertexAttribArray((GLuint)g_skin_attr_weights);
        si_glUseProgram(0);
    }

    if (use_vbo) {
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        si_glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    if (m->texcoords) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    if (m->normals)   glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}

void si_model_draw(SiHandle model, SiVec3 pos, float scale, SiColor tint) {
    si_model_draw_ex(model, pos, (SiVec3){ 0.0f, 1.0f, 0.0f }, 0.0f,
                     (SiVec3){ scale, scale, scale }, tint);
}

void si_model_draw_ex(SiHandle model, SiVec3 pos, SiVec3 rot_axis, float rot_angle,
                      SiVec3 scale, SiColor tint) {
    if (g_cmd3d_count >= SI_MAX_3D_CMDS) return;

    if (g_scene_ov_count > 0) {
        SiModelData* md = si_res_get_model_ptr(model);
        const char* base = (md && md->name[0]) ? md->name : "model";
        size_t blen = strlen(base);
        int dup = 0;
        for (int i = 0; i < g_frame_name_count; i++) {
            if (strncmp(g_frame_names[i], base, blen) == 0 &&
                (g_frame_names[i][blen] == '\0' || g_frame_names[i][blen] == '_')) {
                dup++;
            }
        }
        char inst_name[64];
        if (dup == 0) {
            snprintf(inst_name, sizeof(inst_name), "%.*s", (int)(sizeof(inst_name) - 1), base);
        } else {
            snprintf(inst_name, sizeof(inst_name), "%.50s_%d", base, dup + 1);
        }
        if (g_frame_name_count < SI_MAX_3D_CMDS) {
            snprintf(g_frame_names[g_frame_name_count++], 64, "%s", inst_name);
        }

        SiVec3 dpos, ov_axis, smul;
        float drot = 0.0f;
        if (si_scene_layout_find_obj(inst_name, &dpos, &drot, &ov_axis, &smul)) {
            pos.x += dpos.x; pos.y += dpos.y; pos.z += dpos.z;
            rot_angle += drot;
            if (fabsf(drot) > 1e-4f) rot_axis = ov_axis;
            scale.x *= smul.x; scale.y *= smul.y; scale.z *= smul.z;
        }
    }

    SiDraw3DCmd* c = &g_cmd3d_queue[g_cmd3d_count++];
    c->model     = model;
    c->pos       = pos;
    c->rot_axis  = rot_axis;
    c->rot_angle = rot_angle;
    c->scale     = scale;
    c->tint      = tint;
}

void si_renderer3d_render_shadow_pass(SiVec3 focus, SiVec3 light_dir) {
    g_shadow_pass_ok = false;
    if (g_cmd3d_count <= 0 || !ensure_shadow_resources()) return;

    float ldir_len = sqrtf(light_dir.x * light_dir.x + light_dir.y * light_dir.y + light_dir.z * light_dir.z);
    SiVec3 ld = ldir_len > 1e-5f
        ? (SiVec3){ light_dir.x / ldir_len, light_dir.y / ldir_len, light_dir.z / ldir_len }
        : (SiVec3){ 0.4f, 0.85f, 0.4f };

    SiVec3 eye = { focus.x + ld.x * 22.0f, focus.y + ld.y * 22.0f, focus.z + ld.z * 22.0f };
    float lproj[16], lview[16];
    make_ortho_mat(lproj, -18.0f, 18.0f, -18.0f, 18.0f, 1.0f, 65.0f);
    make_light_look_at(lview, eye, focus);
    mat4_mul(g_light_vp, lproj, lview);

    si_glBindFramebuffer(GL_FRAMEBUFFER, g_shadow_fbo);
    glViewport(0, 0, SI_SHADOW_MAP_SIZE, SI_SHADOW_MAP_SIZE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixf(lproj);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadMatrixf(lview);

    const SiColor white = { 1.0f, 1.0f, 1.0f, 1.0f };
    for (int i = 0; i < g_cmd3d_count; i++) {
        const SiDraw3DCmd* c = &g_cmd3d_queue[i];
        SiModelData* m = si_res_get_model_ptr(c->model);
        if (!m) continue;
        glPushMatrix();
        glTranslatef(c->pos.x, c->pos.y, c->pos.z);
        if (c->rot_angle != 0.0f) {
            glRotatef(c->rot_angle, c->rot_axis.x, c->rot_axis.y, c->rot_axis.z);
        }
        glScalef(c->scale.x, c->scale.y, c->scale.z);
        draw_model_mesh(m, white);
        glPopMatrix();
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    si_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    g_shadow_pass_ok = true;
}

void si_renderer3d_draw_ground_shadow(SiVec3 focus) {
    if (!g_shadow_pass_ok || !g_shadow_gnd_prog || !g_shadow_tex) return;

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    si_glUseProgram(g_shadow_gnd_prog);
    si_glUniformMatrix4fv(g_shadow_loc_lvp, 1, GL_FALSE, g_light_vp);
    si_glUniform1i(g_shadow_loc_map, 0);

    si_glActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_shadow_tex);

    float ext = 18.0f;
    float y = 0.006f;
    glBegin(GL_QUADS);
        glVertex3f(focus.x - ext, y, focus.z - ext);
        glVertex3f(focus.x + ext, y, focus.z - ext);
        glVertex3f(focus.x + ext, y, focus.z + ext);
        glVertex3f(focus.x - ext, y, focus.z + ext);
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    si_glUseProgram(0);
    glDepthMask(GL_TRUE);
}

void si_renderer3d_flush(void) {
    for (int i = 0; i < g_cmd3d_count; i++) {
        const SiDraw3DCmd* c = &g_cmd3d_queue[i];
        SiModelData* m = si_res_get_model_ptr(c->model);
        if (!m) continue;

        /* O(1) 3D Frustum Culling using model's bounding sphere */
        float max_s = fabsf(c->scale.x);
        if (fabsf(c->scale.y) > max_s) max_s = fabsf(c->scale.y);
        if (fabsf(c->scale.z) > max_s) max_s = fabsf(c->scale.z);
        SiVec3 wc = {
            c->pos.x + m->bound_center.x * c->scale.x,
            c->pos.y + m->bound_center.y * c->scale.y,
            c->pos.z + m->bound_center.z * c->scale.z
        };
        if (!frustum_sphere_visible(wc, m->bound_radius * max_s)) {
            continue;
        }

        glPushMatrix();
        glTranslatef(c->pos.x, c->pos.y, c->pos.z);
        if (c->rot_angle != 0.0f) {
            glRotatef(c->rot_angle, c->rot_axis.x, c->rot_axis.y, c->rot_axis.z);
        }
        glScalef(c->scale.x, c->scale.y, c->scale.z);
        draw_model_mesh(m, c->tint);
        glPopMatrix();
    }
    g_cmd3d_count = 0;
}

static void sample_bone_trs(const SiBoneDef* bd, const SiAnimClipData* a, int frame,
                            float t[3], float r[4], float s[3]) {
    t[0] = bd->rest_t[0]; t[1] = bd->rest_t[1]; t[2] = bd->rest_t[2];
    r[0] = bd->rest_r[0]; r[1] = bd->rest_r[1]; r[2] = bd->rest_r[2]; r[3] = bd->rest_r[3];
    s[0] = bd->rest_s[0]; s[1] = bd->rest_s[1]; s[2] = bd->rest_s[2];
    if (!a) return;

    for (int ti = 0; ti < a->track_count; ti++) {
        const SiAnimBoneTrack* tr = &a->tracks[ti];
        if (strcmp(tr->bone_name, bd->name) == 0) {
            if (tr->pos_keys && tr->pos_count > 0) {
                int f = frame % tr->pos_count;
                if (f < 0) f += tr->pos_count;
                t[0] = tr->pos_keys[f * 3 + 0];
                t[1] = tr->pos_keys[f * 3 + 1];
                t[2] = tr->pos_keys[f * 3 + 2];
            }
            if (tr->rot_keys && tr->rot_count > 0) {
                int f = frame % tr->rot_count;
                if (f < 0) f += tr->rot_count;
                r[0] = tr->rot_keys[f * 4 + 0];
                r[1] = tr->rot_keys[f * 4 + 1];
                r[2] = tr->rot_keys[f * 4 + 2];
                r[3] = tr->rot_keys[f * 4 + 3];
            }
            if (tr->scale_keys && tr->scale_count > 0) {
                int f = frame % tr->scale_count;
                if (f < 0) f += tr->scale_count;
                s[0] = tr->scale_keys[f * 3 + 0];
                s[1] = tr->scale_keys[f * 3 + 1];
                s[2] = tr->scale_keys[f * 3 + 2];
            }
            break;
        }
    }
}

static void quat_slerp_arr(const float a[4], const float b[4], float t, float out[4]) {
    float bx = b[0], by = b[1], bz = b[2], bw = b[3];
    float dot = a[0] * bx + a[1] * by + a[2] * bz + a[3] * bw;
    if (dot < 0.0f) {
        dot = -dot;
        bx = -bx; by = -by; bz = -bz; bw = -bw;
    }
    if (dot > 0.9995f) {
        out[0] = a[0] + t * (bx - a[0]);
        out[1] = a[1] + t * (by - a[1]);
        out[2] = a[2] + t * (bz - a[2]);
        out[3] = a[3] + t * (bw - a[3]);
    } else {
        float theta0 = acosf(dot);
        float sin0   = sinf(theta0);
        float s0     = sinf((1.0f - t) * theta0) / sin0;
        float s1     = sinf(t * theta0) / sin0;
        out[0] = s0 * a[0] + s1 * bx;
        out[1] = s0 * a[1] + s1 * by;
        out[2] = s0 * a[2] + s1 * bz;
        out[3] = s0 * a[3] + s1 * bw;
    }
    float len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
    if (len > 1e-6f) {
        out[0] /= len; out[1] /= len; out[2] /= len; out[3] /= len;
    }
}

void si_anim_update_blend(SiHandle model,
                          SiHandle anim_a, int idx_a, int frame_a,
                          SiHandle anim_b, int idx_b, int frame_b,
                          float alpha) {
    SiModelData* m = si_res_get_model_ptr(model);
    if (!m || !m->has_skin || m->bone_count <= 0 || !m->skinned_pos) return;

    SiAnimClipData* ca = si_res_get_anim_ptr(anim_a, idx_a);
    SiAnimClipData* cb = (anim_b != SI_HANDLE_NULL) ? si_res_get_anim_ptr(anim_b, idx_b) : nullptr;
    if (!ca && !cb) return;

    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;

    /* 1. Compute local & hierarchical world bone transforms (with SLERP crossfade if blending) */
    for (int b = 0; b < m->bone_count; b++) {
        const SiBoneDef* bd = &m->bones[b];
        float t[3], r[4], s[3];

        if (!cb || alpha <= 0.001f) {
            sample_bone_trs(bd, ca, frame_a, t, r, s);
        } else if (!ca || alpha >= 0.999f) {
            sample_bone_trs(bd, cb, frame_b, t, r, s);
        } else {
            float ta[3], ra[4], sa[3];
            float tb[3], rb[4], sb[3];
            sample_bone_trs(bd, ca, frame_a, ta, ra, sa);
            sample_bone_trs(bd, cb, frame_b, tb, rb, sb);
            for (int k = 0; k < 3; k++) {
                t[k] = ta[k] + alpha * (tb[k] - ta[k]);
                s[k] = sa[k] + alpha * (sb[k] - sa[k]);
            }
            quat_slerp_arr(ra, rb, alpha, r);
        }

        float local_m[16];
        mat4_from_trs(local_m, t, r, s);
        if (bd->parent >= 0 && bd->parent < b) {
            mat4_mul(g_world_mats[b], g_world_mats[bd->parent], local_m);
        } else {
            mat4_mul(g_world_mats[b], m->armature_mat, local_m);
        }
        mat4_mul(&m->skin_mats[b * 16], g_world_mats[b], bd->inv_bind);
    }
    m->skin_ready = true;

    /* Fast path: when GLSL GPU Skinning is supported, skip CPU vertex loop & VBO upload! */
    if (m->vbo_joints && m->vbo_weights && ensure_gpu_skin_shader()) {
        return;
    }

    /* Fallback path: CPU Linear Blend Skinning for legacy OpenGL drivers without GLSL */
    for (int v = 0; v < m->vertex_count; v++) {
        float px = m->positions[v * 3 + 0];
        float py = m->positions[v * 3 + 1];
        float pz = m->positions[v * 3 + 2];

        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        float wsum = 0.0f;
        for (int k = 0; k < 4; k++) {
            float w = m->weights[v * 4 + k];
            if (w <= 1e-5f) continue;
            uint16_t bi = m->joints[v * 4 + k];
            if ((int)bi >= m->bone_count) continue;
            const float* sm = &m->skin_mats[bi * 16];
            ox += w * (sm[0] * px + sm[4] * py + sm[8]  * pz + sm[12]);
            oy += w * (sm[1] * px + sm[5] * py + sm[9]  * pz + sm[13]);
            oz += w * (sm[2] * px + sm[6] * py + sm[10] * pz + sm[14]);
            wsum += w;
        }
        if (wsum > 1e-5f) {
            m->skinned_pos[v * 3 + 0] = ox;
            m->skinned_pos[v * 3 + 1] = oy;
            m->skinned_pos[v * 3 + 2] = oz;
        } else {
            m->skinned_pos[v * 3 + 0] = px;
            m->skinned_pos[v * 3 + 1] = py;
            m->skinned_pos[v * 3 + 2] = pz;
        }
    }

    /* 3. Stream deformed vertices directly into GPU VBO */
    if (si_gl_has_vbos() && si_glBufferSubData && m->vbo_pos) {
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_pos);
        si_glBufferSubData(GL_ARRAY_BUFFER, 0,
                           (GLsizeiptr)((size_t)m->vertex_count * 3 * sizeof(float)),
                           m->skinned_pos);
        si_glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
}

void si_anim_update(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    si_anim_update_blend(model, anim_set, anim_idx, frame, SI_HANDLE_NULL, 0, 0, 0.0f);
}

void si_anim_update_bones(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    si_anim_update(model, anim_set, anim_idx, frame);
}

bool si_anim_is_model_valid(SiHandle model, SiHandle anim_set, int anim_idx) {
    return si_res_get_model_ptr(model) != NULL &&
           si_res_get_anim_ptr(anim_set, anim_idx) != NULL;
}
