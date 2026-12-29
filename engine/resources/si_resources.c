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
    free(m->ground_cell_start);
    free(m->ground_tris);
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

static void count_mesh_geometry(const cgltf_mesh* mesh, size_t* out_verts, size_t* out_inds) {
    for (size_t pi = 0; pi < mesh->primitives_count; pi++) {
        const cgltf_primitive* prim = &mesh->primitives[pi];
        if (prim->type != cgltf_primitive_type_triangles) continue;
        const cgltf_accessor* pos_acc = NULL;
        for (size_t ai = 0; ai < prim->attributes_count; ai++) {
            if (prim->attributes[ai].type == cgltf_attribute_type_position) {
                pos_acc = prim->attributes[ai].data;
                break;
            }
        }
        if (!pos_acc) continue;
        *out_verts += pos_acc->count;
        *out_inds  += prim->indices ? prim->indices->count : pos_acc->count;
    }
}

static void append_mesh_geometry(const cgltf_data* data, const cgltf_mesh* mesh,
                                 const float* world_mat, SiModelData* mdl,
                                 GLuint* img_tex_cache, size_t img_cache_len,
                                 size_t* v_off, size_t* i_off) {
    for (size_t pi = 0; pi < mesh->primitives_count; pi++) {
        const cgltf_primitive* prim = &mesh->primitives[pi];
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

            if (world_mat) {
                float px = world_mat[0] * p3[0] + world_mat[4] * p3[1] + world_mat[8]  * p3[2] + world_mat[12];
                float py = world_mat[1] * p3[0] + world_mat[5] * p3[1] + world_mat[9]  * p3[2] + world_mat[13];
                float pz = world_mat[2] * p3[0] + world_mat[6] * p3[1] + world_mat[10] * p3[2] + world_mat[14];
                p3[0] = px; p3[1] = py; p3[2] = pz;

                float nx = world_mat[0] * n3[0] + world_mat[4] * n3[1] + world_mat[8]  * n3[2];
                float ny = world_mat[1] * n3[0] + world_mat[5] * n3[1] + world_mat[9]  * n3[2];
                float nz = world_mat[2] * n3[0] + world_mat[6] * n3[1] + world_mat[10] * n3[2];
                float nl = sqrtf(nx * nx + ny * ny + nz * nz);
                if (nl > 1e-6f) { n3[0] = nx / nl; n3[1] = ny / nl; n3[2] = nz / nl; }
            }

            size_t vi = *v_off + v;
            mdl->positions[vi * 3 + 0] = p3[0];
            mdl->positions[vi * 3 + 1] = p3[1];
            mdl->positions[vi * 3 + 2] = p3[2];
            mdl->normals[vi * 3 + 0]   = n3[0];
            mdl->normals[vi * 3 + 1]   = n3[1];
            mdl->normals[vi * 3 + 2]   = n3[2];
            mdl->texcoords[vi * 2 + 0] = uv[0];
            mdl->texcoords[vi * 2 + 1] = uv[1];

            if (mdl->has_skin) {
                cgltf_uint j4[4] = { 0, 0, 0, 0 };
                float w4[4] = { 1, 0, 0, 0 };
                if (jnt_acc && v < jnt_acc->count) cgltf_accessor_read_uint(jnt_acc, v, j4, 4);
                if (wgt_acc && v < wgt_acc->count) cgltf_accessor_read_float(wgt_acc, v, w4, 4);
                for (int k = 0; k < 4; k++) {
                    mdl->joints[vi * 4 + k]   = (uint16_t)j4[k];
                    mdl->joints_f[vi * 4 + k] = (float)j4[k];
                    mdl->weights[vi * 4 + k]  = w4[k];
                }
            }
        }

        size_t sub_start = *i_off;
        if (prim->indices) {
            for (size_t k = 0; k < prim->indices->count; k++) {
                mdl->indices[(*i_off)++] = (uint32_t)(*v_off + cgltf_accessor_read_index(prim->indices, k));
            }
        } else {
            for (size_t k = 0; k < pos_acc->count; k++) {
                mdl->indices[(*i_off)++] = (uint32_t)(*v_off + k);
            }
        }

        /* Record per-primitive material texture and base color */
        if (mdl->submesh_count < SI_MAX_SUBMESHES) {
            SiSubMesh* sm = &mdl->submeshes[mdl->submesh_count++];
            sm->index_offset = (int)sub_start;
            sm->index_count  = (int)(*i_off - sub_start);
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
                    if (img_tex_cache && idx >= 0 && (size_t)idx < img_cache_len) {
                        if (img_tex_cache[idx] == 0) img_tex_cache[idx] = load_gltf_image_tex(img);
                        sm->gl_tex = img_tex_cache[idx];
                    } else {
                        sm->gl_tex = load_gltf_image_tex(img);
                    }
                }
            }
        }

        *v_off += pos_acc->count;
    }
}

static void build_model_ground_grid(SiModelData* m, float minx, float maxx, float minz, float maxz) {
    if (!m || m->has_skin || !m->positions || !m->indices || m->index_count < 3) return;
    float span_x = maxx - minx;
    float span_z = maxz - minz;
    if (span_x < 1e-4f || span_z < 1e-4f) return;

    const int G = SI_GROUND_GRID_RES;
    const int num_cells = G * G;
    int* counts = (int*)calloc((size_t)(num_cells + 1), sizeof(int));
    if (!counts) return;

    float inv_x = (float)G / span_x;
    float inv_z = (float)G / span_z;
    int tri_count = m->index_count / 3;

    /* Pass 1: count walkable (near-horizontal) triangles per XZ grid cell */
    int total_refs = 0;
    for (int t = 0; t < tri_count; t++) {
        uint32_t i0 = m->indices[t * 3 + 0];
        uint32_t i1 = m->indices[t * 3 + 1];
        uint32_t i2 = m->indices[t * 3 + 2];
        const float* p0 = &m->positions[i0 * 3];
        const float* p1 = &m->positions[i1 * 3];
        const float* p2 = &m->positions[i2 * 3];

        float e1x = p1[0] - p0[0], e1y = p1[1] - p0[1], e1z = p1[2] - p0[2];
        float e2x = p2[0] - p0[0], e2y = p2[1] - p0[1], e2z = p2[2] - p0[2];
        float nx = e1y * e2z - e1z * e2y;
        float ny = e1z * e2x - e1x * e2z;
        float nz = e1x * e2y - e1y * e2x;
        float nlen2 = nx * nx + ny * ny + nz * nz;
        if (nlen2 < 1e-10f) continue;
        /* Keep walkable surfaces (slope < ~63 deg, |ny| > 0.45 * |n|) */
        if (ny * ny < 0.2025f * nlen2) continue;

        float tminx = p0[0] < p1[0] ? (p0[0] < p2[0] ? p0[0] : p2[0]) : (p1[0] < p2[0] ? p1[0] : p2[0]);
        float tmaxx = p0[0] > p1[0] ? (p0[0] > p2[0] ? p0[0] : p2[0]) : (p1[0] > p2[0] ? p1[0] : p2[0]);
        float tminz = p0[2] < p1[2] ? (p0[2] < p2[2] ? p0[2] : p2[2]) : (p1[2] < p2[2] ? p1[2] : p2[2]);
        float tmaxz = p0[2] > p1[2] ? (p0[2] > p2[2] ? p0[2] : p2[2]) : (p1[2] > p2[2] ? p1[2] : p2[2]);

        int cx0 = (int)((tminx - minx) * inv_x); if (cx0 < 0) cx0 = 0; if (cx0 >= G) cx0 = G - 1;
        int cx1 = (int)((tmaxx - minx) * inv_x); if (cx1 < 0) cx1 = 0; if (cx1 >= G) cx1 = G - 1;
        int cz0 = (int)((tminz - minz) * inv_z); if (cz0 < 0) cz0 = 0; if (cz0 >= G) cz0 = G - 1;
        int cz1 = (int)((tmaxz - minz) * inv_z); if (cz1 < 0) cz1 = 0; if (cz1 >= G) cz1 = G - 1;

        for (int cz = cz0; cz <= cz1; cz++) {
            for (int cx = cx0; cx <= cx1; cx++) {
                counts[cz * G + cx]++;
                total_refs++;
            }
        }
    }

    if (total_refs == 0) {
        free(counts);
        return;
    }

    uint32_t* tris = (uint32_t*)malloc((size_t)total_refs * sizeof(uint32_t));
    int* cursor    = (int*)malloc((size_t)num_cells * sizeof(int));
    if (!tris || !cursor) {
        free(counts);
        free(tris);
        free(cursor);
        return;
    }

    /* Prefix sum into CSR start array */
    int sum = 0;
    for (int i = 0; i < num_cells; i++) {
        int c = counts[i];
        counts[i] = sum;
        cursor[i] = sum;
        sum += c;
    }
    counts[num_cells] = sum;

    /* Pass 2: populate CSR triangle list */
    for (int t = 0; t < tri_count; t++) {
        uint32_t i0 = m->indices[t * 3 + 0];
        uint32_t i1 = m->indices[t * 3 + 1];
        uint32_t i2 = m->indices[t * 3 + 2];
        const float* p0 = &m->positions[i0 * 3];
        const float* p1 = &m->positions[i1 * 3];
        const float* p2 = &m->positions[i2 * 3];

        float e1x = p1[0] - p0[0], e1y = p1[1] - p0[1], e1z = p1[2] - p0[2];
        float e2x = p2[0] - p0[0], e2y = p2[1] - p0[1], e2z = p2[2] - p0[2];
        float nx = e1y * e2z - e1z * e2y;
        float ny = e1z * e2x - e1x * e2z;
        float nz = e1x * e2y - e1y * e2x;
        float nlen2 = nx * nx + ny * ny + nz * nz;
        if (nlen2 < 1e-10f || ny * ny < 0.2025f * nlen2) continue;

        float tminx = p0[0] < p1[0] ? (p0[0] < p2[0] ? p0[0] : p2[0]) : (p1[0] < p2[0] ? p1[0] : p2[0]);
        float tmaxx = p0[0] > p1[0] ? (p0[0] > p2[0] ? p0[0] : p2[0]) : (p1[0] > p2[0] ? p1[0] : p2[0]);
        float tminz = p0[2] < p1[2] ? (p0[2] < p2[2] ? p0[2] : p2[2]) : (p1[2] < p2[2] ? p1[2] : p2[2]);
        float tmaxz = p0[2] > p1[2] ? (p0[2] > p2[2] ? p0[2] : p2[2]) : (p1[2] > p2[2] ? p1[2] : p2[2]);

        int cx0 = (int)((tminx - minx) * inv_x); if (cx0 < 0) cx0 = 0; if (cx0 >= G) cx0 = G - 1;
        int cx1 = (int)((tmaxx - minx) * inv_x); if (cx1 < 0) cx1 = 0; if (cx1 >= G) cx1 = G - 1;
        int cz0 = (int)((tminz - minz) * inv_z); if (cz0 < 0) cz0 = 0; if (cz0 >= G) cz0 = G - 1;
        int cz1 = (int)((tmaxz - minz) * inv_z); if (cz1 < 0) cz1 = 0; if (cz1 >= G) cz1 = G - 1;

        for (int cz = cz0; cz <= cz1; cz++) {
            for (int cx = cx0; cx <= cx1; cx++) {
                int cell = cz * G + cx;
                tris[cursor[cell]++] = (uint32_t)t;
            }
        }
    }

    free(cursor);
    m->has_ground_grid   = true;
    m->ground_min_x      = minx;
    m->ground_min_z      = minz;
    m->ground_inv_cell_x = inv_x;
    m->ground_inv_cell_z = inv_z;
    m->ground_cell_start = counts;
    m->ground_tris       = tris;
}

float si_model_ground_height(SiHandle handle, SiVec3 world_pos, SiVec3 model_pos, SiVec3 model_scale) {
    SiModelData* m = si_res_get_model_ptr(handle);
    if (!m || !m->has_ground_grid || !m->positions || !m->indices) return world_pos.y;

    float sx = fabsf(model_scale.x) > 1e-5f ? model_scale.x : 1.0f;
    float sy = fabsf(model_scale.y) > 1e-5f ? model_scale.y : 1.0f;
    float sz = fabsf(model_scale.z) > 1e-5f ? model_scale.z : 1.0f;

    float lx = (world_pos.x - model_pos.x) / sx;
    float ly = (world_pos.y - model_pos.y) / sy;
    float lz = (world_pos.z - model_pos.z) / sz;

    const int G = SI_GROUND_GRID_RES;
    int cx = (int)((lx - m->ground_min_x) * m->ground_inv_cell_x);
    int cz = (int)((lz - m->ground_min_z) * m->ground_inv_cell_z);
    if (cx < 0 || cx >= G || cz < 0 || cz >= G) return world_pos.y;

    int cell = cz * G + cx;
    int start = m->ground_cell_start[cell];
    int end   = m->ground_cell_start[cell + 1];

    /* Allow stepping up sidewalks/curbs/stairs up to 1.6 world units above current feet */
    float max_y = ly + (1.6f / fabsf(sy));
    float best_y = -1e30f;
    bool found = false;

    for (int k = start; k < end; k++) {
        uint32_t t = m->ground_tris[k];
        const float* p0 = &m->positions[m->indices[t * 3 + 0] * 3];
        const float* p1 = &m->positions[m->indices[t * 3 + 1] * 3];
        const float* p2 = &m->positions[m->indices[t * 3 + 2] * 3];

        float x0 = p0[0], z0 = p0[2];
        float x1 = p1[0], z1 = p1[2];
        float x2 = p2[0], z2 = p2[2];

        float denom = (z1 - z2) * (x0 - x2) + (x2 - x1) * (z0 - z2);
        if (fabsf(denom) < 1e-8f) continue;
        float inv_d = 1.0f / denom;
        float u = ((z1 - z2) * (lx - x2) + (x2 - x1) * (lz - z2)) * inv_d;
        if (u < -0.001f || u > 1.001f) continue;
        float v = ((z2 - z0) * (lx - x2) + (x0 - x2) * (lz - z2)) * inv_d;
        if (v < -0.001f || v > 1.001f) continue;
        float w = 1.0f - u - v;
        if (w < -0.001f || w > 1.001f) continue;

        float hy = u * p0[1] + v * p1[1] + w * p2[1];
        if (hy <= max_y && hy > best_y) {
            best_y = hy;
            found = true;
        }
    }

    return found ? (best_y * sy + model_pos.y) : world_pos.y;
}

/* ============================================================================
 * Wavefront OBJ + MTL 3D Model Loader (Pure C23, VFS-aware, Zero External Deps)
 * ============================================================================ */

typedef struct {
    char    name[64];
    SiColor base_color;
    char    tex_path[256];
    GLuint  gl_tex;
} SiObjMtl;

static bool str_ends_with_ci(const char* s, const char* suffix) {
    if (!s || !suffix) return false;
    size_t ls = strlen(s), lf = strlen(suffix);
    if (ls < lf) return false;
    const char* p = s + (ls - lf);
    for (size_t i = 0; i < lf; i++) {
        char a = p[i]; if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        char b = suffix[i]; if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return false;
    }
    return true;
}

static void obj_join_dir(const char* base_file, const char* rel, char* out, size_t out_sz) {
    if (!rel || !rel[0]) { out[0] = '\0'; return; }
    /* If rel looks absolute or already has a matching drive letter, use as-is */
    if (rel[0] == '/' || rel[0] == '\\' || (rel[1] == ':' && (rel[2] == '/' || rel[2] == '\\'))) {
        snprintf(out, out_sz, "%s", rel);
        return;
    }
    const char* slash = nullptr;
    for (const char* p = base_file; p && *p; p++) {
        if (*p == '/' || *p == '\\') slash = p;
    }
    if (!slash) {
        snprintf(out, out_sz, "%s", rel);
    } else {
        size_t dlen = (size_t)(slash - base_file) + 1;
        snprintf(out, out_sz, "%.*s%s", (int)dlen, base_file, rel);
    }
}

static void obj_trim_line(char* s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
}

static const char* obj_skip_ws(const char* p) {
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static int parse_mtl_file(const char* mtl_path, SiObjMtl* mtls, int max_mtls) {
    if (!mtl_path || !mtl_path[0]) return 0;
    size_t fsz = 0;
    unsigned char* raw = si_vfs_read_file(mtl_path, &fsz);
    if (!raw || fsz == 0) { free(raw); return 0; }

    char* buf = (char*)malloc(fsz + 1);
    if (!buf) { free(raw); return 0; }
    memcpy(buf, raw, fsz);
    buf[fsz] = '\0';
    free(raw);

    int count = 0;
    int cur = -1;
    char* p = buf;
    while (*p) {
        char* line = p;
        while (*p && *p != '\n') p++;
        if (*p == '\n') *p++ = '\0';
        obj_trim_line(line);
        const char* s = obj_skip_ws(line);
        if (s[0] == '\0' || s[0] == '#') continue;

        if (strncmp(s, "newmtl", 6) == 0 && (s[6] == ' ' || s[6] == '\t')) {
            const char* name = obj_skip_ws(s + 6);
            if (count < max_mtls && name[0]) {
                cur = count++;
                memset(&mtls[cur], 0, sizeof(mtls[cur]));
                snprintf(mtls[cur].name, sizeof(mtls[cur].name), "%.*s",
                         (int)(sizeof(mtls[cur].name) - 1), name);
                mtls[cur].base_color = (SiColor){ 1.0f, 1.0f, 1.0f, 1.0f };
            } else {
                cur = -1;
            }
        } else if (cur >= 0 && strncmp(s, "Kd", 2) == 0 && (s[2] == ' ' || s[2] == '\t')) {
            float r = 1.0f, g = 1.0f, b = 1.0f;
            if (sscanf(s + 2, "%f %f %f", &r, &g, &b) == 3) {
                mtls[cur].base_color.r = r;
                mtls[cur].base_color.g = g;
                mtls[cur].base_color.b = b;
            }
        } else if (cur >= 0 && s[0] == 'd' && (s[1] == ' ' || s[1] == '\t')) {
            float a = 1.0f;
            if (sscanf(s + 1, "%f", &a) == 1) mtls[cur].base_color.a = a;
        } else if (cur >= 0 && strncmp(s, "Tr", 2) == 0 && (s[2] == ' ' || s[2] == '\t')) {
            float tr = 0.0f;
            if (sscanf(s + 2, "%f", &tr) == 1) mtls[cur].base_color.a = 1.0f - tr;
        } else if (cur >= 0 && strncmp(s, "map_Kd", 6) == 0 && (s[6] == ' ' || s[6] == '\t')) {
            const char* t = obj_skip_ws(s + 6);
            /* Skip optional MTL texture flags like -s u v w, -o u v w, -bm x */
            while (t[0] == '-') {
                while (*t && *t != ' ' && *t != '\t') t++;
                t = obj_skip_ws(t);
                while (*t && ((*t >= '0' && *t <= '9') || *t == '.' || *t == '-' || *t == '+')) {
                    while (*t && *t != ' ' && *t != '\t') t++;
                    t = obj_skip_ws(t);
                }
            }
            if (t[0]) {
                obj_join_dir(mtl_path, t, mtls[cur].tex_path, sizeof(mtls[cur].tex_path));
            }
        }
    }

    /* Upload unique diffuse textures (cached by path within this MTL) */
    for (int i = 0; i < count; i++) {
        if (!mtls[i].tex_path[0]) continue;
        bool reused = false;
        for (int j = 0; j < i; j++) {
            if (mtls[j].gl_tex && strcmp(mtls[j].tex_path, mtls[i].tex_path) == 0) {
                mtls[i].gl_tex = mtls[j].gl_tex;
                reused = true;
                break;
            }
        }
        if (reused) continue;

        size_t tsz = 0;
        unsigned char* tbuf = si_vfs_read_file(mtls[i].tex_path, &tsz);
        if (tbuf && tsz > 0) {
            int w = 0, h = 0, comp = 0;
            unsigned char* px = stbi_load_from_memory(tbuf, (int)tsz, &w, &h, &comp, 4);
            if (px) {
                mtls[i].gl_tex = upload_rgba_texture(px, w, h);
                stbi_image_free(px);
            }
        }
        free(tbuf);
    }

    free(buf);
    return count;
}

static bool obj_parse_face_vert(const char* tok, int nv, int nvt, int nvn,
                                int* out_v, int* out_vt, int* out_vn) {
    *out_v = -1; *out_vt = -1; *out_vn = -1;
    char* end = nullptr;
    long v = strtol(tok, &end, 10);
    if (end == tok) return false;
    *out_v = (v > 0) ? (int)(v - 1) : (nv + (int)v);

    if (*end == '/') {
        const char* p2 = end + 1;
        if (*p2 != '/' && *p2 != '\0') {
            long vt = strtol(p2, &end, 10);
            if (end != p2) *out_vt = (vt > 0) ? (int)(vt - 1) : (nvt + (int)vt);
        } else {
            end = (char*)p2;
        }
        if (*end == '/') {
            const char* p3 = end + 1;
            if (*p3 != '\0') {
                long vn = strtol(p3, &end, 10);
                if (end != p3) *out_vn = (vn > 0) ? (int)(vn - 1) : (nvn + (int)vn);
            }
        }
    }
    return (*out_v >= 0 && *out_v < nv);
}

static void fill_model_base_name(const char* filepath, char out[64]) {
    if (!filepath || !filepath[0]) { snprintf(out, 64, "model"); return; }
    const char* base = filepath;
    for (const char* p = filepath; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    size_t i = 0;
    while (base[i] && base[i] != '.' && i < 63) {
        char c = base[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_') {
            out[i] = c;
        } else {
            out[i] = '_';
        }
        i++;
    }
    out[i] = '\0';
    if (i == 0) snprintf(out, 64, "model");
}

SiHandle si_model_load_obj(const char* obj_path, const char* mtl_path) {
    if (!obj_path || !obj_path[0]) return SI_HANDLE_NULL;

    size_t fsz = 0;
    unsigned char* raw = si_vfs_read_file(obj_path, &fsz);
    if (!raw || fsz == 0) { free(raw); return SI_HANDLE_NULL; }

    char* buf = (char*)malloc(fsz + 1);
    if (!buf) { free(raw); return SI_HANDLE_NULL; }
    memcpy(buf, raw, fsz);
    buf[fsz] = '\0';
    free(raw);

    /* Temporary growing arrays for OBJ parsing (freed before returning) */
    size_t vp_cnt = 0, vp_cap = 256;
    size_t vt_cnt = 0, vt_cap = 256;
    size_t vn_cnt = 0, vn_cap = 256;
    float* vp = (float*)malloc(vp_cap * 3 * sizeof(float));
    float* vt = (float*)malloc(vt_cap * 2 * sizeof(float));
    float* vn = (float*)malloc(vn_cap * 3 * sizeof(float));

    size_t ov_cnt = 0, ov_cap = 512;
    float*    out_pos = (float*)malloc(ov_cap * 3 * sizeof(float));
    float*    out_nrm = (float*)malloc(ov_cap * 3 * sizeof(float));
    float*    out_uv  = (float*)malloc(ov_cap * 2 * sizeof(float));
    uint32_t* out_idx = (uint32_t*)malloc(ov_cap * sizeof(uint32_t));

    SiObjMtl* mtls = (SiObjMtl*)calloc(SI_MAX_SUBMESHES, sizeof(SiObjMtl));
    int mtl_count = 0;
    bool mtl_loaded = false;

    if (!vp || !vt || !vn || !out_pos || !out_nrm || !out_uv || !out_idx || !mtls) {
        free(buf); free(vp); free(vt); free(vn);
        free(out_pos); free(out_nrm); free(out_uv); free(out_idx); free(mtls);
        return SI_HANDLE_NULL;
    }

    if (mtl_path && mtl_path[0]) {
        mtl_count = parse_mtl_file(mtl_path, mtls, SI_MAX_SUBMESHES);
        mtl_loaded = true;
    }

    SiModelData mdl;
    memset(&mdl, 0, sizeof(mdl));
    fill_model_base_name(obj_path, mdl.name);
    mat4_identity(mdl.armature_mat);
    int cur_mtl = -1;
    int active_sm = -1;

    char* p = buf;
    while (*p) {
        char* line = p;
        while (*p && *p != '\n') p++;
        if (*p == '\n') *p++ = '\0';
        obj_trim_line(line);
        const char* s = obj_skip_ws(line);
        if (s[0] == '\0' || s[0] == '#') continue;

        if (s[0] == 'v' && (s[1] == ' ' || s[1] == '\t')) {
            float x = 0, y = 0, z = 0;
            if (sscanf(s + 1, "%f %f %f", &x, &y, &z) == 3) {
                if (vp_cnt >= vp_cap) {
                    vp_cap *= 2;
                    float* tmp = (float*)realloc(vp, vp_cap * 3 * sizeof(float));
                    if (!tmp) break;
                    vp = tmp;
                }
                vp[vp_cnt * 3 + 0] = x; vp[vp_cnt * 3 + 1] = y; vp[vp_cnt * 3 + 2] = z;
                vp_cnt++;
            }
        } else if (s[0] == 'v' && s[1] == 't' && (s[2] == ' ' || s[2] == '\t')) {
            float u = 0, v = 0;
            if (sscanf(s + 2, "%f %f", &u, &v) >= 2) {
                if (vt_cnt >= vt_cap) {
                    vt_cap *= 2;
                    float* tmp = (float*)realloc(vt, vt_cap * 2 * sizeof(float));
                    if (!tmp) break;
                    vt = tmp;
                }
                vt[vt_cnt * 2 + 0] = u;
                vt[vt_cnt * 2 + 1] = 1.0f - v; /* Flip V for OpenGL/stb_image */
                vt_cnt++;
            }
        } else if (s[0] == 'v' && s[1] == 'n' && (s[2] == ' ' || s[2] == '\t')) {
            float nx = 0, ny = 1, nz = 0;
            if (sscanf(s + 2, "%f %f %f", &nx, &ny, &nz) == 3) {
                if (vn_cnt >= vn_cap) {
                    vn_cap *= 2;
                    float* tmp = (float*)realloc(vn, vn_cap * 3 * sizeof(float));
                    if (!tmp) break;
                    vn = tmp;
                }
                vn[vn_cnt * 3 + 0] = nx; vn[vn_cnt * 3 + 1] = ny; vn[vn_cnt * 3 + 2] = nz;
                vn_cnt++;
            }
        } else if (!mtl_loaded && strncmp(s, "mtllib", 6) == 0 && (s[6] == ' ' || s[6] == '\t')) {
            const char* mname = obj_skip_ws(s + 6);
            if (mname[0]) {
                char full_mtl[512];
                obj_join_dir(obj_path, mname, full_mtl, sizeof(full_mtl));
                mtl_count = parse_mtl_file(full_mtl, mtls, SI_MAX_SUBMESHES);
                mtl_loaded = true;
            }
        } else if (strncmp(s, "usemtl", 6) == 0 && (s[6] == ' ' || s[6] == '\t')) {
            const char* mname = obj_skip_ws(s + 6);
            cur_mtl = -1;
            for (int i = 0; i < mtl_count; i++) {
                if (strcmp(mtls[i].name, mname) == 0) { cur_mtl = i; break; }
            }
            active_sm = -1;
        } else if (s[0] == 'f' && (s[1] == ' ' || s[1] == '\t')) {
            int fv[64], fvt[64], fvn[64];
            int fc = 0;
            const char* t = obj_skip_ws(s + 1);
            while (*t && fc < 64) {
                const char* start = t;
                while (*t && *t != ' ' && *t != '\t') t++;
                char tok[64];
                size_t tlen = (size_t)(t - start);
                if (tlen >= sizeof(tok)) tlen = sizeof(tok) - 1;
                memcpy(tok, start, tlen);
                tok[tlen] = '\0';
                if (obj_parse_face_vert(tok, (int)vp_cnt, (int)vt_cnt, (int)vn_cnt,
                                        &fv[fc], &fvt[fc], &fvn[fc])) {
                    fc++;
                }
                t = obj_skip_ws(t);
            }
            if (fc < 3) continue;

            if (active_sm < 0 && mdl.submesh_count < SI_MAX_SUBMESHES) {
                active_sm = mdl.submesh_count++;
                SiSubMesh* sm = &mdl.submeshes[active_sm];
                sm->index_offset = (int)ov_cnt;
                sm->index_count  = 0;
                if (cur_mtl >= 0 && cur_mtl < mtl_count) {
                    sm->gl_tex     = mtls[cur_mtl].gl_tex;
                    sm->base_color = mtls[cur_mtl].base_color;
                } else {
                    sm->gl_tex     = 0;
                    sm->base_color = (SiColor){ 1.0f, 1.0f, 1.0f, 1.0f };
                }
            }

            /* Triangle fan triangulation for triangles, quads, and convex n-gons */
            for (int k = 1; k + 1 < fc; k++) {
                int tri_i[3]  = { fv[0],  fv[k],  fv[k + 1]  };
                int tri_t[3]  = { fvt[0], fvt[k], fvt[k + 1] };
                int tri_n[3]  = { fvn[0], fvn[k], fvn[k + 1] };

                if (ov_cnt + 3 > ov_cap) {
                    ov_cap *= 2;
                    float* tp = (float*)realloc(out_pos, ov_cap * 3 * sizeof(float));
                    float* tn = (float*)realloc(out_nrm, ov_cap * 3 * sizeof(float));
                    float* tu = (float*)realloc(out_uv,  ov_cap * 2 * sizeof(float));
                    uint32_t* ti = (uint32_t*)realloc(out_idx, ov_cap * sizeof(uint32_t));
                    if (!tp || !tn || !tu || !ti) break;
                    out_pos = tp; out_nrm = tn; out_uv = tu; out_idx = ti;
                }

                /* Compute fallback face normal when vn is omitted */
                float fnx = 0.0f, fny = 1.0f, fnz = 0.0f;
                if (tri_n[0] < 0 || tri_n[1] < 0 || tri_n[2] < 0) {
                    const float* a = &vp[tri_i[0] * 3];
                    const float* b = &vp[tri_i[1] * 3];
                    const float* c = &vp[tri_i[2] * 3];
                    float e1x = b[0] - a[0], e1y = b[1] - a[1], e1z = b[2] - a[2];
                    float e2x = c[0] - a[0], e2y = c[1] - a[1], e2z = c[2] - a[2];
                    fnx = e1y * e2z - e1z * e2y;
                    fny = e1z * e2x - e1x * e2z;
                    fnz = e1x * e2y - e1y * e2x;
                    float fl = sqrtf(fnx * fnx + fny * fny + fnz * fnz);
                    if (fl > 1e-6f) { fnx /= fl; fny /= fl; fnz /= fl; }
                }

                for (int c = 0; c < 3; c++) {
                    size_t dst = ov_cnt;
                    out_pos[dst * 3 + 0] = vp[tri_i[c] * 3 + 0];
                    out_pos[dst * 3 + 1] = vp[tri_i[c] * 3 + 1];
                    out_pos[dst * 3 + 2] = vp[tri_i[c] * 3 + 2];

                    if (tri_n[c] >= 0 && (size_t)tri_n[c] < vn_cnt) {
                        out_nrm[dst * 3 + 0] = vn[tri_n[c] * 3 + 0];
                        out_nrm[dst * 3 + 1] = vn[tri_n[c] * 3 + 1];
                        out_nrm[dst * 3 + 2] = vn[tri_n[c] * 3 + 2];
                    } else {
                        out_nrm[dst * 3 + 0] = fnx;
                        out_nrm[dst * 3 + 1] = fny;
                        out_nrm[dst * 3 + 2] = fnz;
                    }

                    if (tri_t[c] >= 0 && (size_t)tri_t[c] < vt_cnt) {
                        out_uv[dst * 2 + 0] = vt[tri_t[c] * 2 + 0];
                        out_uv[dst * 2 + 1] = vt[tri_t[c] * 2 + 1];
                    } else {
                        out_uv[dst * 2 + 0] = 0.0f;
                        out_uv[dst * 2 + 1] = 0.0f;
                    }

                    out_idx[dst] = (uint32_t)dst;
                    ov_cnt++;
                    if (active_sm >= 0) mdl.submeshes[active_sm].index_count++;
                }
            }
        }
    }

    free(buf); free(vp); free(vt); free(vn); free(mtls);

    if (ov_cnt == 0) {
        free(out_pos); free(out_nrm); free(out_uv); free(out_idx);
        return SI_HANDLE_NULL;
    }

    mdl.positions    = out_pos;
    mdl.normals      = out_nrm;
    mdl.texcoords    = out_uv;
    mdl.indices      = out_idx;
    mdl.vertex_count = (int)ov_cnt;
    mdl.index_count  = (int)ov_cnt;

    float minx = out_pos[0], maxx = out_pos[0];
    float miny = out_pos[1], maxy = out_pos[1];
    float minz = out_pos[2], maxz = out_pos[2];
    for (int v = 1; v < mdl.vertex_count; v++) {
        float x = out_pos[v * 3 + 0], y = out_pos[v * 3 + 1], z = out_pos[v * 3 + 2];
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
        if (z < minz) minz = z;
        if (z > maxz) maxz = z;
    }
    mdl.bound_center = (SiVec3){ (minx + maxx) * 0.5f, (miny + maxy) * 0.5f, (minz + maxz) * 0.5f };
    float dx = (maxx - minx) * 0.5f, dy = (maxy - miny) * 0.5f, dz = (maxz - minz) * 0.5f;
    mdl.bound_radius = sqrtf(dx * dx + dy * dy + dz * dz) * 1.15f + 0.5f;
    build_model_ground_grid(&mdl, minx, maxx, minz, maxz);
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

SiHandle si_model_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;
    if (str_ends_with_ci(filepath, ".obj")) {
        return si_model_load_obj(filepath, nullptr);
    }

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

    bool has_skin = (data->skins_count > 0 && data->skins[0].joints_count > 0);
    bool use_node_transforms = false;
    if (!has_skin) {
        for (size_t ni = 0; ni < data->nodes_count; ni++) {
            if (data->nodes[ni].mesh != NULL) { use_node_transforms = true; break; }
        }
    }

    size_t total_verts = 0, total_inds = 0;
    if (use_node_transforms) {
        for (size_t ni = 0; ni < data->nodes_count; ni++) {
            if (data->nodes[ni].mesh) {
                count_mesh_geometry(data->nodes[ni].mesh, &total_verts, &total_inds);
            }
        }
    } else {
        for (size_t mi = 0; mi < data->meshes_count; mi++) {
            count_mesh_geometry(&data->meshes[mi], &total_verts, &total_inds);
        }
    }

    if (total_verts == 0 || total_inds == 0) {
        cgltf_free(data);
        free(fbuf);
        return SI_HANDLE_NULL;
    }

    SiModelData mdl;
    memset(&mdl, 0, sizeof(mdl));
    fill_model_base_name(filepath, mdl.name);
    mat4_identity(mdl.armature_mat);
    mdl.has_skin    = has_skin;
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
    size_t img_cache_len = data->images_count;
    GLuint* img_tex_cache = img_cache_len > 0 ? (GLuint*)calloc(img_cache_len, sizeof(GLuint)) : NULL;

    size_t v_off = 0, i_off = 0;
    if (use_node_transforms) {
        for (size_t ni = 0; ni < data->nodes_count; ni++) {
            const cgltf_node* node = &data->nodes[ni];
            if (!node->mesh) continue;
            float wm[16];
            cgltf_node_transform_world(node, wm);
            append_mesh_geometry(data, node->mesh, wm, &mdl,
                                 img_tex_cache, img_cache_len, &v_off, &i_off);
        }
    } else {
        for (size_t mi = 0; mi < data->meshes_count; mi++) {
            append_mesh_geometry(data, &data->meshes[mi], NULL, &mdl,
                                 img_tex_cache, img_cache_len, &v_off, &i_off);
        }
    }
    free(img_tex_cache);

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

    /* Compute local-space bounding sphere for O(1) 3D Frustum Culling */
    if (mdl.vertex_count > 0 && mdl.positions) {
        float minx = mdl.positions[0], maxx = mdl.positions[0];
        float miny = mdl.positions[1], maxy = mdl.positions[1];
        float minz = mdl.positions[2], maxz = mdl.positions[2];
        for (int v = 1; v < mdl.vertex_count; v++) {
            float x = mdl.positions[v * 3 + 0];
            float y = mdl.positions[v * 3 + 1];
            float z = mdl.positions[v * 3 + 2];
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
            if (y < miny) miny = y;
            if (y > maxy) maxy = y;
            if (z < minz) minz = z;
            if (z > maxz) maxz = z;
        }
        mdl.bound_center = (SiVec3){ (minx + maxx) * 0.5f, (miny + maxy) * 0.5f, (minz + maxz) * 0.5f };
        float dx = (maxx - minx) * 0.5f;
        float dy = (maxy - miny) * 0.5f;
        float dz = (maxz - minz) * 0.5f;
        /* Pad radius slightly for skeletal animations extending limbs */
        mdl.bound_radius = sqrtf(dx * dx + dy * dy + dz * dz) * 1.25f + 0.5f;
        build_model_ground_grid(&mdl, minx, maxx, minz, maxz);
    } else {
        mdl.bound_center = (SiVec3){ 0.0f, 0.0f, 0.0f };
        mdl.bound_radius = 2.0f;
    }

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

int si_anim_get_frame_count(SiHandle handle, int anim_idx) {
    SiAnimClipData* c = si_res_get_anim_ptr(handle, anim_idx);
    return c ? c->frame_count : 0;
}

SiAnimClipData* si_res_get_anim_ptr(SiHandle handle, int anim_idx) {
    if (!si_anim_is_valid(handle)) return NULL;
    SiAnimSetData* s = &g_anm_pool[SI_HANDLE_INDEX(handle)].data;
    if (anim_idx < 0 || anim_idx >= s->clip_count) return NULL;
    return &s->clips[anim_idx];
}
