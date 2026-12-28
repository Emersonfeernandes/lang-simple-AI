#include "si_renderer3d.h"
#include "../core/si_platform_internal.h"
#include "../graphics/si_gl_loader.h"
#include "../resources/si_resources_internal.h"
#include <math.h>
#include <string.h>

#define SI_MAX_3D_CMDS 256

typedef struct {
    SiHandle model;
    SiVec3   pos;
    SiVec3   rot_axis;
    float    rot_angle;
    SiVec3   scale;
    SiColor  tint;
} SiDraw3DCmd;

static SiDraw3DCmd g_cmd3d_queue[SI_MAX_3D_CMDS];
static int         g_cmd3d_count = 0;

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

void si_renderer3d_begin_queue(void) {
    g_cmd3d_count = 0;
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
    SiDraw3DCmd* c = &g_cmd3d_queue[g_cmd3d_count++];
    c->model     = model;
    c->pos       = pos;
    c->rot_axis  = rot_axis;
    c->rot_angle = rot_angle;
    c->scale     = scale;
    c->tint      = tint;
}

void si_renderer3d_flush(void) {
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
        draw_model_mesh(m, c->tint);
        glPopMatrix();
    }
    g_cmd3d_count = 0;
}

void si_anim_update(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    SiModelData* m = si_res_get_model_ptr(model);
    SiAnimClipData* a = si_res_get_anim_ptr(anim_set, anim_idx);
    if (!m || !a || !m->has_skin || m->bone_count <= 0 || !m->skinned_pos) return;

    /* 1. Compute local & hierarchical world bone transforms for this frame */
    for (int b = 0; b < m->bone_count; b++) {
        const SiBoneDef* bd = &m->bones[b];
        float t[3] = { bd->rest_t[0], bd->rest_t[1], bd->rest_t[2] };
        float r[4] = { bd->rest_r[0], bd->rest_r[1], bd->rest_r[2], bd->rest_r[3] };
        float s[3] = { bd->rest_s[0], bd->rest_s[1], bd->rest_s[2] };

        /* Find matching bone track in animation clip */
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

void si_anim_update_bones(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    si_anim_update(model, anim_set, anim_idx, frame);
}

bool si_anim_is_model_valid(SiHandle model, SiHandle anim_set, int anim_idx) {
    return si_res_get_model_ptr(model) != NULL &&
           si_res_get_anim_ptr(anim_set, anim_idx) != NULL;
}
