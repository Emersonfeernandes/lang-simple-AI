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

/* Static scratch matrices for zero-malloc CPU Linear Blend Skinning */
static float g_world_mats[SI_MAX_BONES][16];
static float g_skin_mats[SI_MAX_BONES][16];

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
    const float* cpu_pos = (m->has_skin && m->skinned_pos) ? m->skinned_pos : m->positions;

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

            glColor4f(tint.r * sm->base_color.r, tint.g * sm->base_color.g,
                      tint.b * sm->base_color.b, tint.a * sm->base_color.a);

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
        glColor4f(tint.r, tint.g, tint.b, tint.a);
        if (use_vbo) {
            glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, (const void*)0);
        } else {
            glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, m->indices);
        }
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
        mat4_mul(g_skin_mats[b], g_world_mats[b], bd->inv_bind);
    }

    /* 2. Linear Blend Skinning (4 bone influences per vertex, zero malloc) */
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
            const float* sm = g_skin_mats[bi];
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
