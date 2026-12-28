#include "si_resources_internal.h"
#include "si_vfs.h"
#include "../graphics/si_gl_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif
#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"
#define CGLTF_IMPLEMENTATION
#include "third_party/cgltf.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

typedef struct { bool active; uint16_t gen; SiImageData   data; } SiImgSlot;
typedef struct { bool active; uint16_t gen; SiTextureData data; } SiTexSlot;
typedef struct { bool active; uint16_t gen; SiModelData   data; } SiMdlSlot;
typedef struct { bool active; uint16_t gen; SiAnimSetData data; } SiAnmSlot;

#define SI_HANDLE_MAKE(idx, gen) (((uint32_t)(gen) << 16) | ((uint32_t)(idx) + 1U))
#define SI_HANDLE_INDEX(h)       ((uint16_t)(((h) & 0xFFFFU) - 1U))
#define SI_HANDLE_GEN(h)         ((uint16_t)((h) >> 16))

static SiImgSlot g_img_pool[SI_MAX_IMAGES];
static SiTexSlot g_tex_pool[SI_MAX_TEXTURES];
static SiMdlSlot g_mdl_pool[SI_MAX_MODELS];
static SiAnmSlot g_anm_pool[SI_MAX_ANIM_SETS];

static GLuint upload_rgba_texture(const unsigned char* rgba, int w, int h) {
    if (!rgba || w <= 0 || h <= 0) return 0;
    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0) return 0;
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

static void upload_model_vbos(SiModelData* m) {
    if (!m || !si_gl_has_vbos() || m->vertex_count <= 0 || m->index_count <= 0) return;

    GLenum usage = m->has_skin ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;
    if (m->positions) {
        si_glGenBuffers(1, &m->vbo_pos);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_pos);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 3 * sizeof(float)),
                        m->positions, usage);
    }
    if (m->normals) {
        si_glGenBuffers(1, &m->vbo_nrm);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_nrm);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 3 * sizeof(float)),
                        m->normals, GL_STATIC_DRAW);
    }
    if (m->texcoords) {
        si_glGenBuffers(1, &m->vbo_uv);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_uv);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 2 * sizeof(float)),
                        m->texcoords, GL_STATIC_DRAW);
    }
    if (m->has_skin && m->joints_f && m->weights) {
        si_glGenBuffers(1, &m->vbo_joints);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_joints);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 4 * sizeof(float)),
                        m->joints_f, GL_STATIC_DRAW);

        si_glGenBuffers(1, &m->vbo_weights);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_weights);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 4 * sizeof(float)),
                        m->weights, GL_STATIC_DRAW);
    }
    if (m->indices) {
        si_glGenBuffers(1, &m->ebo_idx);
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ebo_idx);
        si_glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->index_count * sizeof(uint32_t)),
                        m->indices, GL_STATIC_DRAW);
    }
    si_glBindBuffer(GL_ARRAY_BUFFER, 0);
    si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

static void free_model_data(SiModelData* m) {
    if (!m) return;
    if (si_gl_has_vbos()) {
        if (m->vbo_pos)     si_glDeleteBuffers(1, &m->vbo_pos);
        if (m->vbo_nrm)     si_glDeleteBuffers(1, &m->vbo_nrm);
        if (m->vbo_uv)      si_glDeleteBuffers(1, &m->vbo_uv);
        if (m->vbo_joints)  si_glDeleteBuffers(1, &m->vbo_joints);
        if (m->vbo_weights) si_glDeleteBuffers(1, &m->vbo_weights);
        if (m->ebo_idx)     si_glDeleteBuffers(1, &m->ebo_idx);
    }
    for (int i = 0; i < m->submesh_count; i++) {
        GLuint tid = m->submeshes[i].gl_tex;
        if (tid) {
            bool dup = false;
            for (int j = 0; j < i; j++) {
                if (m->submeshes[j].gl_tex == tid) { dup = true; break; }
            }
            if (!dup) glDeleteTextures(1, &tid);
        }
    }
    free(m->positions);
    free(m->skinned_pos);
    free(m->normals);
    free(m->texcoords);
    free(m->joints);
    free(m->joints_f);
    free(m->weights);
    free(m->indices);
    memset(m, 0, sizeof(*m));
}

static void free_anim_set_data(SiAnimSetData* s) {
    if (!s || !s->clips) return;
    for (int i = 0; i < s->clip_count; i++) {
        for (int t = 0; t < s->clips[i].track_count; t++) {
            free(s->clips[i].tracks[t].pos_keys);
            free(s->clips[i].tracks[t].rot_keys);
            free(s->clips[i].tracks[t].scale_keys);
        }
        free(s->clips[i].tracks);
    }
    free(s->clips);
    s->clips = NULL;
    s->clip_count = 0;
}

void si_resources_init(void) {
    memset(g_img_pool, 0, sizeof(g_img_pool));
    memset(g_tex_pool, 0, sizeof(g_tex_pool));
    memset(g_mdl_pool, 0, sizeof(g_mdl_pool));
    memset(g_anm_pool, 0, sizeof(g_anm_pool));
    for (int i = 0; i < SI_MAX_IMAGES;    i++) g_img_pool[i].gen = 1;
    for (int i = 0; i < SI_MAX_TEXTURES;  i++) g_tex_pool[i].gen = 1;
    for (int i = 0; i < SI_MAX_MODELS;    i++) g_mdl_pool[i].gen = 1;
    for (int i = 0; i < SI_MAX_ANIM_SETS; i++) g_anm_pool[i].gen = 1;
}

void si_resources_shutdown(void) {
    for (int i = 0; i < SI_MAX_ANIM_SETS; i++) {
        if (g_anm_pool[i].active) {
            free_anim_set_data(&g_anm_pool[i].data);
            g_anm_pool[i].active = false;
        }
    }
    for (int i = 0; i < SI_MAX_MODELS; i++) {
        if (g_mdl_pool[i].active) {
            free_model_data(&g_mdl_pool[i].data);
            g_mdl_pool[i].active = false;
        }
    }
    for (int i = 0; i < SI_MAX_TEXTURES; i++) {
        if (g_tex_pool[i].active) {
            if (g_tex_pool[i].data.gl_id) glDeleteTextures(1, &g_tex_pool[i].data.gl_id);
            g_tex_pool[i].active = false;
        }
    }
    for (int i = 0; i < SI_MAX_IMAGES; i++) {
        if (g_img_pool[i].active) {
            if (g_img_pool[i].data.pixels) stbi_image_free(g_img_pool[i].data.pixels);
            g_img_pool[i].active = false;
        }
    }
}

/* ============================================================================
 * Images & Textures (stb_image -> OpenGL)
 * ============================================================================ */

SiHandle si_image_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;
    size_t fsz = 0;
    unsigned char* fbuf = si_vfs_read_file(filepath, &fsz);
    if (!fbuf || fsz == 0) { free(fbuf); return SI_HANDLE_NULL; }
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(fbuf, (int)fsz, &w, &h, &comp, 4);
    free(fbuf);
    if (!px) return SI_HANDLE_NULL;

    for (uint16_t i = 0; i < SI_MAX_IMAGES; i++) {
        if (!g_img_pool[i].active) {
            g_img_pool[i].active = true;
            g_img_pool[i].data.pixels = px;
            g_img_pool[i].data.width = w;
            g_img_pool[i].data.height = h;
            return SI_HANDLE_MAKE(i, g_img_pool[i].gen);
        }
    }
    stbi_image_free(px);
    return SI_HANDLE_NULL;
}

void si_image_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    if (idx >= SI_MAX_IMAGES || !g_img_pool[idx].active || g_img_pool[idx].gen != gen) return;
    if (g_img_pool[idx].data.pixels) stbi_image_free(g_img_pool[idx].data.pixels);
    g_img_pool[idx].data.pixels = NULL;
    g_img_pool[idx].active = false;
    g_img_pool[idx].gen++;
    if (g_img_pool[idx].gen == 0) g_img_pool[idx].gen = 1;
}

bool si_image_is_valid(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return false;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    return idx < SI_MAX_IMAGES && g_img_pool[idx].active && g_img_pool[idx].gen == gen;
}

SiHandle si_texture_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;
    size_t fsz = 0;
    unsigned char* fbuf = si_vfs_read_file(filepath, &fsz);
    if (!fbuf || fsz == 0) { free(fbuf); return SI_HANDLE_NULL; }
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(fbuf, (int)fsz, &w, &h, &comp, 4);
    free(fbuf);
    if (!px) return SI_HANDLE_NULL;

    GLuint gl_id = upload_rgba_texture(px, w, h);
    stbi_image_free(px);
    if (gl_id == 0) return SI_HANDLE_NULL;

    for (uint16_t i = 0; i < SI_MAX_TEXTURES; i++) {
        if (!g_tex_pool[i].active) {
            g_tex_pool[i].active = true;
            g_tex_pool[i].data.gl_id = gl_id;
            g_tex_pool[i].data.width = w;
            g_tex_pool[i].data.height = h;
            return SI_HANDLE_MAKE(i, g_tex_pool[i].gen);
        }
    }
    glDeleteTextures(1, &gl_id);
    return SI_HANDLE_NULL;
}

SiHandle si_texture_load_from_image(SiHandle image_handle) {
    if (!si_image_is_valid(image_handle)) return SI_HANDLE_NULL;
    SiImageData* img = &g_img_pool[SI_HANDLE_INDEX(image_handle)].data;
    GLuint gl_id = upload_rgba_texture(img->pixels, img->width, img->height);
    if (gl_id == 0) return SI_HANDLE_NULL;

    for (uint16_t i = 0; i < SI_MAX_TEXTURES; i++) {
        if (!g_tex_pool[i].active) {
            g_tex_pool[i].active = true;
            g_tex_pool[i].data.gl_id = gl_id;
            g_tex_pool[i].data.width = img->width;
            g_tex_pool[i].data.height = img->height;
            return SI_HANDLE_MAKE(i, g_tex_pool[i].gen);
        }
    }
    glDeleteTextures(1, &gl_id);
    return SI_HANDLE_NULL;
}

void si_texture_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    if (idx >= SI_MAX_TEXTURES || !g_tex_pool[idx].active || g_tex_pool[idx].gen != gen) return;
    if (g_tex_pool[idx].data.gl_id) glDeleteTextures(1, &g_tex_pool[idx].data.gl_id);
    g_tex_pool[idx].data.gl_id = 0;
    g_tex_pool[idx].active = false;
    g_tex_pool[idx].gen++;
    if (g_tex_pool[idx].gen == 0) g_tex_pool[idx].gen = 1;
}

bool si_texture_is_valid(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return false;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    return idx < SI_MAX_TEXTURES && g_tex_pool[idx].active && g_tex_pool[idx].gen == gen;
}

SiTextureData* si_res_get_texture_ptr(SiHandle handle) {
    if (!si_texture_is_valid(handle)) return NULL;
    return &g_tex_pool[SI_HANDLE_INDEX(handle)].data;
}

void si_texture_set_filter(SiHandle handle, bool pixel_art) {
    SiTextureData* t = si_res_get_texture_ptr(handle);
    if (!t || t->gl_id == 0) return;
    GLint mode = pixel_art ? GL_NEAREST : GL_LINEAR;
    glBindTexture(GL_TEXTURE_2D, t->gl_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mode);
    glBindTexture(GL_TEXTURE_2D, 0);
}

SiVec2 si_texture_get_size(SiHandle handle) {
    SiTextureData* t = si_res_get_texture_ptr(handle);
    if (!t) return (SiVec2){ 0.0f, 0.0f };
    return (SiVec2){ (float)t->width, (float)t->height };
}

/* ============================================================================
 * 3D Models (cgltf .glb/.gltf with per-primitive textures + glTF skinning)
 * ============================================================================ */

static GLuint load_gltf_image_tex(const cgltf_image* img) {
    if (!img || !img->buffer_view || !img->buffer_view->buffer || !img->buffer_view->buffer->data) {
        return 0;
    }
    const unsigned char* bytes = (const unsigned char*)img->buffer_view->buffer->data + img->buffer_view->offset;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(bytes, (int)img->buffer_view->size, &w, &h, &comp, 4);
    if (!px) return 0;
    GLuint id = upload_rgba_texture(px, w, h);
    stbi_image_free(px);
    return id;
}

static void mat4_identity(float m[16]) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

SiHandle si_model_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;

    size_t fsz = 0;
    unsigned char* fbuf = si_vfs_read_file(filepath, &fsz);
    if (!fbuf || fsz == 0) { free(fbuf); return SI_HANDLE_NULL; }

    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data* data = NULL;
    if (cgltf_parse(&opts, fbuf, fsz, &data) != cgltf_result_success) {
        free(fbuf);
        return SI_HANDLE_NULL;
    }
    if (cgltf_load_buffers(&opts, data, filepath) != cgltf_result_success) {
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    size_t total_verts = 0, total_inds = 0;
    for (size_t mi = 0; mi < data->meshes_count; mi++) {
        for (size_t pi = 0; pi < data->meshes[mi].primitives_count; pi++) {
            const cgltf_primitive* prim = &data->meshes[mi].primitives[pi];
            if (prim->type != cgltf_primitive_type_triangles) continue;
            const cgltf_accessor* pos_acc = NULL;
            for (size_t ai = 0; ai < prim->attributes_count; ai++) {
                if (prim->attributes[ai].type == cgltf_attribute_type_position) {
                    pos_acc = prim->attributes[ai].data;
                    break;
                }
            }
            if (!pos_acc) continue;
            total_verts += pos_acc->count;
            total_inds += prim->indices ? prim->indices->count : pos_acc->count;
        }
    }

    if (total_verts == 0 || total_inds == 0) {
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    SiModelData mdl;
    memset(&mdl, 0, sizeof(mdl));
    mat4_identity(mdl.armature_mat);
    mdl.has_skin    = (data->skins_count > 0 && data->skins[0].joints_count > 0);
    for (int bi = 0; bi < SI_MAX_BONES; bi++) {
        mat4_identity(&mdl.skin_mats[bi * 16]);
    }
    mdl.positions   = (float*)calloc(total_verts * 3, sizeof(float));
    mdl.skinned_pos = mdl.has_skin ? (float*)calloc(total_verts * 3, sizeof(float)) : NULL;
    mdl.normals     = (float*)calloc(total_verts * 3, sizeof(float));
    mdl.texcoords   = (float*)calloc(total_verts * 2, sizeof(float));
    mdl.joints      = mdl.has_skin ? (uint16_t*)calloc(total_verts * 4, sizeof(uint16_t)) : NULL;
    mdl.joints_f    = mdl.has_skin ? (float*)calloc(total_verts * 4, sizeof(float)) : NULL;
    mdl.weights     = mdl.has_skin ? (float*)calloc(total_verts * 4, sizeof(float)) : NULL;
    mdl.indices     = (uint32_t*)calloc(total_inds, sizeof(uint32_t));

    if (!mdl.positions || !mdl.normals || !mdl.texcoords || !mdl.indices ||
        (mdl.has_skin && (!mdl.skinned_pos || !mdl.joints || !mdl.joints_f || !mdl.weights))) {
        free_model_data(&mdl);
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    /* Cache uploaded GL textures per cgltf_image index to avoid duplicate uploads */
    GLuint img_tex_cache[64];
    memset(img_tex_cache, 0, sizeof(img_tex_cache));

    size_t v_off = 0, i_off = 0;
    for (size_t mi = 0; mi < data->meshes_count; mi++) {
        for (size_t pi = 0; pi < data->meshes[mi].primitives_count; pi++) {
            const cgltf_primitive* prim = &data->meshes[mi].primitives[pi];
            if (prim->type != cgltf_primitive_type_triangles) continue;
            const cgltf_accessor *pos_acc = NULL, *nrm_acc = NULL, *uv_acc = NULL;
            const cgltf_accessor *jnt_acc = NULL, *wgt_acc = NULL;
            for (size_t ai = 0; ai < prim->attributes_count; ai++) {
                const cgltf_attribute* at = &prim->attributes[ai];
                if (at->type == cgltf_attribute_type_position) pos_acc = at->data;
                else if (at->type == cgltf_attribute_type_normal) nrm_acc = at->data;
                else if (at->type == cgltf_attribute_type_texcoord && at->index == 0) uv_acc = at->data;
                else if (at->type == cgltf_attribute_type_joints && at->index == 0) jnt_acc = at->data;
                else if (at->type == cgltf_attribute_type_weights && at->index == 0) wgt_acc = at->data;
            }
            if (!pos_acc) continue;

            for (size_t v = 0; v < pos_acc->count; v++) {
                float p3[3] = { 0, 0, 0 }, n3[3] = { 0, 1, 0 }, uv[2] = { 0, 0 };
                cgltf_accessor_read_float(pos_acc, v, p3, 3);
                if (nrm_acc && v < nrm_acc->count) cgltf_accessor_read_float(nrm_acc, v, n3, 3);
                if (uv_acc  && v < uv_acc->count)  cgltf_accessor_read_float(uv_acc,  v, uv, 2);

                mdl.positions[(v_off + v) * 3 + 0] = p3[0];
                mdl.positions[(v_off + v) * 3 + 1] = p3[1];
                mdl.positions[(v_off + v) * 3 + 2] = p3[2];
                mdl.normals[(v_off + v) * 3 + 0]   = n3[0];
                mdl.normals[(v_off + v) * 3 + 1]   = n3[1];
                mdl.normals[(v_off + v) * 3 + 2]   = n3[2];
                mdl.texcoords[(v_off + v) * 2 + 0] = uv[0];
                mdl.texcoords[(v_off + v) * 2 + 1] = uv[1];

                if (mdl.has_skin) {
                    cgltf_uint j4[4] = { 0, 0, 0, 0 };
                    float w4[4] = { 1, 0, 0, 0 };
                    if (jnt_acc && v < jnt_acc->count) cgltf_accessor_read_uint(jnt_acc, v, j4, 4);
                    if (wgt_acc && v < wgt_acc->count) cgltf_accessor_read_float(wgt_acc, v, w4, 4);
                    for (int k = 0; k < 4; k++) {
                        mdl.joints[(v_off + v) * 4 + k]   = (uint16_t)j4[k];
                        mdl.joints_f[(v_off + v) * 4 + k] = (float)j4[k];
                        mdl.weights[(v_off + v) * 4 + k]  = w4[k];
                    }
                }
            }

            size_t sub_start = i_off;
            if (prim->indices) {
                for (size_t k = 0; k < prim->indices->count; k++) {
                    mdl.indices[i_off++] = (uint32_t)(v_off + cgltf_accessor_read_index(prim->indices, k));
                }
            } else {
                for (size_t k = 0; k < pos_acc->count; k++) {
                    mdl.indices[i_off++] = (uint32_t)(v_off + k);
                }
            }

            /* Record per-primitive material texture and base color */
            if (mdl.submesh_count < SI_MAX_SUBMESHES) {
                SiSubMesh* sm = &mdl.submeshes[mdl.submesh_count++];
                sm->index_offset = (int)sub_start;
                sm->index_count  = (int)(i_off - sub_start);
                sm->gl_tex       = 0;
                sm->base_color   = (SiColor){ 1.0f, 1.0f, 1.0f, 1.0f };

                if (prim->material && prim->material->has_pbr_metallic_roughness) {
                    const cgltf_pbr_metallic_roughness* pbr = &prim->material->pbr_metallic_roughness;
                    sm->base_color = (SiColor){
                        pbr->base_color_factor[0], pbr->base_color_factor[1],
                        pbr->base_color_factor[2], pbr->base_color_factor[3]
                    };
                    if (pbr->base_color_texture.texture && pbr->base_color_texture.texture->image) {
                        const cgltf_image* img = pbr->base_color_texture.texture->image;
                        ptrdiff_t idx = img - data->images;
                        if (idx >= 0 && idx < 64) {
                            if (img_tex_cache[idx] == 0) img_tex_cache[idx] = load_gltf_image_tex(img);
                            sm->gl_tex = img_tex_cache[idx];
                        } else {
                            sm->gl_tex = load_gltf_image_tex(img);
                        }
                    }
                }
            }

            v_off += pos_acc->count;
        }
    }

    mdl.vertex_count = (int)v_off;
    mdl.index_count  = (int)i_off;
    if (mdl.has_skin && mdl.skinned_pos) {
        memcpy(mdl.skinned_pos, mdl.positions, (size_t)mdl.vertex_count * 3 * sizeof(float));
    }

    /* Extract skeletal hierarchy & inverse bind matrices */
    if (mdl.has_skin) {
        const cgltf_skin* sk = &data->skins[0];
        int bc = (int)sk->joints_count;
        if (bc > SI_MAX_BONES) bc = SI_MAX_BONES;
        mdl.bone_count = bc;

        if (sk->joints[0] && sk->joints[0]->parent) {
            cgltf_node_transform_world(sk->joints[0]->parent, mdl.armature_mat);
        }

        for (int b = 0; b < bc; b++) {
            const cgltf_node* jn = sk->joints[b];
            SiBoneDef* bd = &mdl.bones[b];
            snprintf(bd->name, sizeof(bd->name), "%s", (jn && jn->name) ? jn->name : "");
            bd->parent = -1;
            if (jn && jn->parent) {
                for (int p = 0; p < bc; p++) {
                    if (sk->joints[p] == jn->parent) { bd->parent = (int16_t)p; break; }
                }
            }

            if (sk->inverse_bind_matrices && (size_t)b < sk->inverse_bind_matrices->count) {
                cgltf_accessor_read_float(sk->inverse_bind_matrices, (size_t)b, bd->inv_bind, 16);
            } else {
                mat4_identity(bd->inv_bind);
            }

            bd->rest_t[0] = (jn && jn->has_translation) ? jn->translation[0] : 0.0f;
            bd->rest_t[1] = (jn && jn->has_translation) ? jn->translation[1] : 0.0f;
            bd->rest_t[2] = (jn && jn->has_translation) ? jn->translation[2] : 0.0f;
            bd->rest_r[0] = (jn && jn->has_rotation)    ? jn->rotation[0]    : 0.0f;
            bd->rest_r[1] = (jn && jn->has_rotation)    ? jn->rotation[1]    : 0.0f;
            bd->rest_r[2] = (jn && jn->has_rotation)    ? jn->rotation[2]    : 0.0f;
            bd->rest_r[3] = (jn && jn->has_rotation)    ? jn->rotation[3]    : 1.0f;
            bd->rest_s[0] = (jn && jn->has_scale)       ? jn->scale[0]       : 1.0f;
            bd->rest_s[1] = (jn && jn->has_scale)       ? jn->scale[1]       : 1.0f;
            bd->rest_s[2] = (jn && jn->has_scale)       ? jn->scale[2]       : 1.0f;
        }
    }

    cgltf_free(data);
    free(fbuf);
    upload_model_vbos(&mdl);

    for (uint16_t i = 0; i < SI_MAX_MODELS; i++) {
        if (!g_mdl_pool[i].active) {
            g_mdl_pool[i].active = true;
            g_mdl_pool[i].data = mdl;
            return SI_HANDLE_MAKE(i, g_mdl_pool[i].gen);
        }
    }
    free_model_data(&mdl);
    return SI_HANDLE_NULL;
}

SiHandle si_model_load_cube(float w, float h, float d) {
    float hx = w * 0.5f, hy = h * 0.5f, hz = d * 0.5f;
    static const float k_pos[24 * 3] = {
        -1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1,
         1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1,
        -1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1,-1,
        -1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1, 1,
         1,-1, 1,  1,-1,-1,  1, 1,-1,  1, 1, 1,
        -1,-1,-1, -1,-1, 1, -1, 1, 1, -1, 1,-1
    };
    static const float k_nrm[24 * 3] = {
         0, 0, 1,  0, 0, 1,  0, 0, 1,  0, 0, 1,
         0, 0,-1,  0, 0,-1,  0, 0,-1,  0, 0,-1,
         0, 1, 0,  0, 1, 0,  0, 1, 0,  0, 1, 0,
         0,-1, 0,  0,-1, 0,  0,-1, 0,  0,-1, 0,
         1, 0, 0,  1, 0, 0,  1, 0, 0,  1, 0, 0,
        -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0
    };
    static const uint32_t k_idx[36] = {
         0, 1, 2,  0, 2, 3,   4, 5, 6,  4, 6, 7,
         8, 9,10,  8,10,11,  12,13,14, 12,14,15,
        16,17,18, 16,18,19,  20,21,22, 20,22,23
    };

    SiModelData mdl;
    memset(&mdl, 0, sizeof(mdl));
    mat4_identity(mdl.armature_mat);
    mdl.positions = (float*)malloc(sizeof(k_pos));
    mdl.normals   = (float*)malloc(sizeof(k_nrm));
    mdl.indices   = (uint32_t*)malloc(sizeof(k_idx));
    if (!mdl.positions || !mdl.normals || !mdl.indices) {
        free_model_data(&mdl);
        return SI_HANDLE_NULL;
    }

    for (int v = 0; v < 24; v++) {
        mdl.positions[v * 3 + 0] = k_pos[v * 3 + 0] * hx;
        mdl.positions[v * 3 + 1] = k_pos[v * 3 + 1] * hy;
        mdl.positions[v * 3 + 2] = k_pos[v * 3 + 2] * hz;
    }
    memcpy(mdl.normals, k_nrm, sizeof(k_nrm));
    memcpy(mdl.indices, k_idx, sizeof(k_idx));
    mdl.vertex_count = 24;
    mdl.index_count  = 36;
    mdl.submesh_count = 1;
    mdl.submeshes[0].index_offset = 0;
    mdl.submeshes[0].index_count  = 36;
    mdl.submeshes[0].base_color   = (SiColor){ 1.0f, 1.0f, 1.0f, 1.0f };
    upload_model_vbos(&mdl);

    for (uint16_t i = 0; i < SI_MAX_MODELS; i++) {
        if (!g_mdl_pool[i].active) {
            g_mdl_pool[i].active = true;
            g_mdl_pool[i].data = mdl;
            return SI_HANDLE_MAKE(i, g_mdl_pool[i].gen);
        }
    }
    free_model_data(&mdl);
    return SI_HANDLE_NULL;
}

void si_model_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    if (idx >= SI_MAX_MODELS || !g_mdl_pool[idx].active || g_mdl_pool[idx].gen != gen) return;
    free_model_data(&g_mdl_pool[idx].data);
    g_mdl_pool[idx].active = false;
    g_mdl_pool[idx].gen++;
    if (g_mdl_pool[idx].gen == 0) g_mdl_pool[idx].gen = 1;
}

bool si_model_is_valid(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return false;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    return idx < SI_MAX_MODELS && g_mdl_pool[idx].active && g_mdl_pool[idx].gen == gen;
}

SiModelData* si_res_get_model_ptr(SiHandle handle) {
    if (!si_model_is_valid(handle)) return NULL;
    return &g_mdl_pool[SI_HANDLE_INDEX(handle)].data;
}

/* ============================================================================
 * 3D Skeletal Animations (per-bone T/R/S keyframe tracks from cgltf)
 * ============================================================================ */

static int find_or_add_track(SiAnimClipData* clip, const char* bname, int cap) {
    for (int i = 0; i < clip->track_count; i++) {
        if (strcmp(clip->tracks[i].bone_name, bname) == 0) return i;
    }
    if (clip->track_count >= cap) return -1;
    int idx = clip->track_count++;
    memset(&clip->tracks[idx], 0, sizeof(SiAnimBoneTrack));
    snprintf(clip->tracks[idx].bone_name, sizeof(clip->tracks[idx].bone_name), "%s", bname);
    return idx;
}

SiHandle si_anim_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;

    size_t fsz = 0;
    unsigned char* fbuf = si_vfs_read_file(filepath, &fsz);
    if (!fbuf || fsz == 0) { free(fbuf); return SI_HANDLE_NULL; }

    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data* data = NULL;
    if (cgltf_parse(&opts, fbuf, fsz, &data) != cgltf_result_success) {
        free(fbuf);
        return SI_HANDLE_NULL;
    }
    if (cgltf_load_buffers(&opts, data, filepath) != cgltf_result_success || data->animations_count == 0) {
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    int count = (int)data->animations_count;
    SiAnimClipData* clips = (SiAnimClipData*)calloc((size_t)count, sizeof(SiAnimClipData));
    if (!clips) {
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    for (int ai = 0; ai < count; ai++) {
        const cgltf_animation* anim = &data->animations[ai];
        SiAnimClipData* dst = &clips[ai];
        dst->frame_count = 1;
        int max_tracks = (int)anim->channels_count;
        if (max_tracks > SI_MAX_BONES) max_tracks = SI_MAX_BONES;
        if (max_tracks <= 0) continue;

        dst->tracks = (SiAnimBoneTrack*)calloc((size_t)max_tracks, sizeof(SiAnimBoneTrack));
        if (!dst->tracks) continue;

        for (size_t ci = 0; ci < anim->channels_count; ci++) {
            const cgltf_animation_channel* ch = &anim->channels[ci];
            if (!ch->target_node || !ch->target_node->name || !ch->sampler || !ch->sampler->output) continue;
            int ti = find_or_add_track(dst, ch->target_node->name, max_tracks);
            if (ti < 0) continue;

            const cgltf_accessor* out = ch->sampler->output;
            int n = (int)out->count;
            if (n <= 0) continue;
            if (n > dst->frame_count) dst->frame_count = n;

            SiAnimBoneTrack* tr = &dst->tracks[ti];
            if (ch->target_path == cgltf_animation_path_type_translation && !tr->pos_keys) {
                tr->pos_keys = (float*)malloc((size_t)n * 3 * sizeof(float));
                if (tr->pos_keys) {
                    tr->pos_count = n;
                    for (int f = 0; f < n; f++) cgltf_accessor_read_float(out, (size_t)f, &tr->pos_keys[f * 3], 3);
                }
            } else if (ch->target_path == cgltf_animation_path_type_rotation && !tr->rot_keys) {
                tr->rot_keys = (float*)malloc((size_t)n * 4 * sizeof(float));
                if (tr->rot_keys) {
                    tr->rot_count = n;
                    for (int f = 0; f < n; f++) cgltf_accessor_read_float(out, (size_t)f, &tr->rot_keys[f * 4], 4);
                }
            } else if (ch->target_path == cgltf_animation_path_type_scale && !tr->scale_keys) {
                tr->scale_keys = (float*)malloc((size_t)n * 3 * sizeof(float));
                if (tr->scale_keys) {
                    tr->scale_count = n;
                    for (int f = 0; f < n; f++) cgltf_accessor_read_float(out, (size_t)f, &tr->scale_keys[f * 3], 3);
                }
            }
        }
    }
    cgltf_free(data);
    free(fbuf);

    for (uint16_t i = 0; i < SI_MAX_ANIM_SETS; i++) {
        if (!g_anm_pool[i].active) {
            g_anm_pool[i].active = true;
            g_anm_pool[i].data.clips = clips;
            g_anm_pool[i].data.clip_count = count;
            return SI_HANDLE_MAKE(i, g_anm_pool[i].gen);
        }
    }
    SiAnimSetData tmp = { clips, count };
    free_anim_set_data(&tmp);
    return SI_HANDLE_NULL;
}

void si_anim_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    if (idx >= SI_MAX_ANIM_SETS || !g_anm_pool[idx].active || g_anm_pool[idx].gen != gen) return;
    free_anim_set_data(&g_anm_pool[idx].data);
    g_anm_pool[idx].active = false;
    g_anm_pool[idx].gen++;
    if (g_anm_pool[idx].gen == 0) g_anm_pool[idx].gen = 1;
}

bool si_anim_is_valid(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return false;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    return idx < SI_MAX_ANIM_SETS && g_anm_pool[idx].active && g_anm_pool[idx].gen == gen;
}

int si_anim_get_count(SiHandle handle) {
    if (!si_anim_is_valid(handle)) return 0;
    return g_anm_pool[SI_HANDLE_INDEX(handle)].data.clip_count;
}

SiAnimClipData* si_res_get_anim_ptr(SiHandle handle, int anim_idx) {
    if (!si_anim_is_valid(handle)) return NULL;
    SiAnimSetData* s = &g_anm_pool[SI_HANDLE_INDEX(handle)].data;
    if (anim_idx < 0 || anim_idx >= s->clip_count) return NULL;
    return &s->clips[anim_idx];
}
