#include "si_renderer3d.h"
#include "../core/si_platform_internal.h"
#include "../graphics/si_gl_loader.h"
#include "../resources/si_resources_internal.h"

static void draw_model_mesh(const SiModelData* m, SiColor tint) {
    if (!m || m->index_count <= 0) return;
    glColor4f(tint.r, tint.g, tint.b, tint.a);

    if (si_gl_has_vbos() && m->vbo_pos && m->ebo_idx) {
        /* Fast path: draw directly from GPU VRAM (VBO + EBO) */
        glEnableClientState(GL_VERTEX_ARRAY);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_pos);
        glVertexPointer(3, GL_FLOAT, 0, (const void*)0);

        if (m->vbo_nrm) {
            glEnableClientState(GL_NORMAL_ARRAY);
            si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_nrm);
            glNormalPointer(GL_FLOAT, 0, (const void*)0);
        }

        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ebo_idx);
        glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, (const void*)0);

        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        si_glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (m->vbo_nrm) glDisableClientState(GL_NORMAL_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        return;
    }

    /* Fallback path: client-side vertex arrays */
    if (!m->positions || !m->indices) return;
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, m->positions);
    if (m->normals) {
        glEnableClientState(GL_NORMAL_ARRAY);
        glNormalPointer(GL_FLOAT, 0, m->normals);
    }
    glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, m->indices);
    if (m->normals) glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}

void si_model_draw(SiHandle model, SiVec3 pos, float scale, SiColor tint) {
    SiModelData* m = si_res_get_model_ptr(model);
    if (!m) return;
    glPushMatrix();
    glTranslatef(pos.x + m->anim_pos.x, pos.y + m->anim_pos.y, pos.z + m->anim_pos.z);
    glScalef(scale * m->anim_scale.x, scale * m->anim_scale.y, scale * m->anim_scale.z);
    draw_model_mesh(m, tint);
    glPopMatrix();
}

void si_model_draw_ex(SiHandle model, SiVec3 pos, SiVec3 rot_axis, float rot_angle,
                      SiVec3 scale, SiColor tint) {
    SiModelData* m = si_res_get_model_ptr(model);
    if (!m) return;
    glPushMatrix();
    glTranslatef(pos.x + m->anim_pos.x, pos.y + m->anim_pos.y, pos.z + m->anim_pos.z);
    glRotatef(rot_angle, rot_axis.x, rot_axis.y, rot_axis.z);
    glScalef(scale.x * m->anim_scale.x, scale.y * m->anim_scale.y, scale.z * m->anim_scale.z);
    draw_model_mesh(m, tint);
    glPopMatrix();
}

void si_anim_update(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    SiModelData* m = si_res_get_model_ptr(model);
    SiAnimClipData* a = si_res_get_anim_ptr(anim_set, anim_idx);
    if (!m || !a || a->frame_count <= 0) return;
    int f = frame % a->frame_count;
    if (f < 0) f += a->frame_count;
    if (a->has_pos)   m->anim_pos   = a->pos_frames[f];
    if (a->has_scale) m->anim_scale = a->scale_frames[f];
}

void si_anim_update_bones(SiHandle model, SiHandle anim_set, int anim_idx, int frame) {
    si_anim_update(model, anim_set, anim_idx, frame);
}

bool si_anim_is_model_valid(SiHandle model, SiHandle anim_set, int anim_idx) {
    return si_res_get_model_ptr(model) != NULL &&
           si_res_get_anim_ptr(anim_set, anim_idx) != NULL;
}
