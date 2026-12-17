#include "si_resources_internal.h"
#include "../graphics/si_gl_loader.h"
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

    if (m->positions) {
        si_glGenBuffers(1, &m->vbo_pos);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_pos);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 3 * sizeof(float)),
                        m->positions, GL_STATIC_DRAW);
    }
    if (m->normals) {
        si_glGenBuffers(1, &m->vbo_nrm);
        si_glBindBuffer(GL_ARRAY_BUFFER, m->vbo_nrm);
        si_glBufferData(GL_ARRAY_BUFFER,
                        (GLsizeiptr)((size_t)m->vertex_count * 3 * sizeof(float)),
                        m->normals, GL_STATIC_DRAW);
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
        if (m->vbo_pos) si_glDeleteBuffers(1, &m->vbo_pos);
        if (m->vbo_nrm) si_glDeleteBuffers(1, &m->vbo_nrm);
        if (m->ebo_idx) si_glDeleteBuffers(1, &m->ebo_idx);
    }
    free(m->positions);
    free(m->normals);
    free(m->indices);
    memset(m, 0, sizeof(*m));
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
            free(g_anm_pool[i].data.clips);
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
            if (g_tex_pool[i].data.gl_id) {
                glDeleteTextures(1, &g_tex_pool[i].data.gl_id);
            }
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
 * Images (stb_image)
 * ============================================================================ */

SiHandle si_image_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load(filepath, &w, &h, &comp, 4);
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

/* ============================================================================
 * Textures (OpenGL)
 * ============================================================================ */

SiHandle si_texture_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load(filepath, &w, &h, &comp, 4);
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

/* ============================================================================
 * 3D Models (cgltf .glb/.gltf + procedural cube)
 * ============================================================================ */

SiHandle si_model_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;

    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data* data = NULL;
    if (cgltf_parse_file(&opts, filepath, &data) != cgltf_result_success) return SI_HANDLE_NULL;
    if (cgltf_load_buffers(&opts, data, filepath) != cgltf_result_success) {
        cgltf_free(data);
        return SI_HANDLE_NULL;
    }

    /* Count total vertices and indices across all mesh primitives */
    size_t total_verts = 0;
    size_t total_inds = 0;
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
        return SI_HANDLE_NULL;
    }

    SiModelData mdl;
    memset(&mdl, 0, sizeof(mdl));
    mdl.positions = (float*)calloc(total_verts * 3, sizeof(float));
    mdl.normals   = (float*)calloc(total_verts * 3, sizeof(float));
    mdl.indices   = (uint32_t*)calloc(total_inds, sizeof(uint32_t));
    mdl.anim_scale = (SiVec3){ 1.0f, 1.0f, 1.0f };
    if (!mdl.positions || !mdl.normals || !mdl.indices) {
        free_model_data(&mdl);
        cgltf_free(data);
        return SI_HANDLE_NULL;
    }

    size_t v_off = 0, i_off = 0;
    for (size_t mi = 0; mi < data->meshes_count; mi++) {
        for (size_t pi = 0; pi < data->meshes[mi].primitives_count; pi++) {
            const cgltf_primitive* prim = &data->meshes[mi].primitives[pi];
            if (prim->type != cgltf_primitive_type_triangles) continue;
            const cgltf_accessor* pos_acc = NULL;
            const cgltf_accessor* nrm_acc = NULL;
            for (size_t ai = 0; ai < prim->attributes_count; ai++) {
                if (prim->attributes[ai].type == cgltf_attribute_type_position) pos_acc = prim->attributes[ai].data;
                if (prim->attributes[ai].type == cgltf_attribute_type_normal)   nrm_acc = prim->attributes[ai].data;
            }
            if (!pos_acc) continue;

            for (size_t v = 0; v < pos_acc->count; v++) {
                float p3[3] = { 0.0f, 0.0f, 0.0f };
                float n3[3] = { 0.0f, 1.0f, 0.0f };
                cgltf_accessor_read_float(pos_acc, v, p3, 3);
                if (nrm_acc && v < nrm_acc->count) cgltf_accessor_read_float(nrm_acc, v, n3, 3);
                mdl.positions[(v_off + v) * 3 + 0] = p3[0];
                mdl.positions[(v_off + v) * 3 + 1] = p3[1];
                mdl.positions[(v_off + v) * 3 + 2] = p3[2];
                mdl.normals[(v_off + v) * 3 + 0]   = n3[0];
                mdl.normals[(v_off + v) * 3 + 1]   = n3[1];
                mdl.normals[(v_off + v) * 3 + 2]   = n3[2];
            }

            if (prim->indices) {
                for (size_t k = 0; k < prim->indices->count; k++) {
                    mdl.indices[i_off++] = (uint32_t)(v_off + cgltf_accessor_read_index(prim->indices, k));
                }
            } else {
                for (size_t k = 0; k < pos_acc->count; k++) {
                    mdl.indices[i_off++] = (uint32_t)(v_off + k);
                }
            }
            v_off += pos_acc->count;
        }
    }

    mdl.vertex_count = (int)v_off;
    mdl.index_count  = (int)i_off;
    cgltf_free(data);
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
        -1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1, /* Front */
         1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1, /* Back */
        -1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1,-1, /* Top */
        -1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1, 1, /* Bottom */
         1,-1, 1,  1,-1,-1,  1, 1,-1,  1, 1, 1, /* Right */
        -1,-1,-1, -1,-1, 1, -1, 1, 1, -1, 1,-1  /* Left */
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
    mdl.positions = (float*)malloc(sizeof(k_pos));
    mdl.normals   = (float*)malloc(sizeof(k_nrm));
    mdl.indices   = (uint32_t*)malloc(sizeof(k_idx));
    mdl.anim_scale = (SiVec3){ 1.0f, 1.0f, 1.0f };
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
 * 3D Animations (cgltf keyframe tracks)
 * ============================================================================ */

SiHandle si_anim_load(const char* filepath) {
    if (!filepath || !filepath[0]) return SI_HANDLE_NULL;

    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data* data = NULL;
    if (cgltf_parse_file(&opts, filepath, &data) != cgltf_result_success) return SI_HANDLE_NULL;
    if (cgltf_load_buffers(&opts, data, filepath) != cgltf_result_success || data->animations_count == 0) {
        cgltf_free(data);
        return SI_HANDLE_NULL;
    }

    int count = (int)data->animations_count;
    SiAnimClipData* clips = (SiAnimClipData*)calloc((size_t)count, sizeof(SiAnimClipData));
    if (!clips) {
        cgltf_free(data);
        return SI_HANDLE_NULL;
    }

    for (int ai = 0; ai < count; ai++) {
        const cgltf_animation* anim = &data->animations[ai];
        SiAnimClipData* dst = &clips[ai];
        dst->frame_count = 1;
        for (size_t ci = 0; ci < anim->channels_count; ci++) {
            const cgltf_animation_channel* ch = &anim->channels[ci];
            if (!ch->sampler || !ch->sampler->output) continue;
            const cgltf_accessor* out = ch->sampler->output;
            int n = (int)out->count;
            if (n > SI_MAX_ANIM_FRAMES) n = SI_MAX_ANIM_FRAMES;
            if (n > dst->frame_count) dst->frame_count = n;

            if (ch->target_path == cgltf_animation_path_type_translation && !dst->has_pos) {
                dst->has_pos = true;
                for (int f = 0; f < n; f++) {
                    float v[3] = { 0.0f, 0.0f, 0.0f };
                    cgltf_accessor_read_float(out, (size_t)f, v, 3);
                    dst->pos_frames[f] = (SiVec3){ v[0], v[1], v[2] };
                }
            } else if (ch->target_path == cgltf_animation_path_type_scale && !dst->has_scale) {
                dst->has_scale = true;
                for (int f = 0; f < n; f++) {
                    float v[3] = { 1.0f, 1.0f, 1.0f };
                    cgltf_accessor_read_float(out, (size_t)f, v, 3);
                    dst->scale_frames[f] = (SiVec3){ v[0], v[1], v[2] };
                }
            }
        }
    }
    cgltf_free(data);

    for (uint16_t i = 0; i < SI_MAX_ANIM_SETS; i++) {
        if (!g_anm_pool[i].active) {
            g_anm_pool[i].active = true;
            g_anm_pool[i].data.clips = clips;
            g_anm_pool[i].data.clip_count = count;
            return SI_HANDLE_MAKE(i, g_anm_pool[i].gen);
        }
    }
    free(clips);
    return SI_HANDLE_NULL;
}

void si_anim_unload(SiHandle handle) {
    if (handle == SI_HANDLE_NULL) return;
    uint16_t idx = SI_HANDLE_INDEX(handle), gen = SI_HANDLE_GEN(handle);
    if (idx >= SI_MAX_ANIM_SETS || !g_anm_pool[idx].active || g_anm_pool[idx].gen != gen) return;
    free(g_anm_pool[idx].data.clips);
    g_anm_pool[idx].data.clips = NULL;
    g_anm_pool[idx].data.clip_count = 0;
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
