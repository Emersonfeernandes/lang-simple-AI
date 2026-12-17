#ifndef SI_ENGINE_RESOURCES_INTERNAL_H
#define SI_ENGINE_RESOURCES_INTERNAL_H

#include "si_resources.h"
#include "../core/si_platform_internal.h"
#include <stdint.h>

typedef struct {
    unsigned char* pixels;
    int            width;
    int            height;
} SiImageData;

typedef struct {
    GLuint gl_id;
    int    width;
    int    height;
} SiTextureData;

typedef struct {
    float*    positions;    /* 3 floats per vertex */
    float*    normals;      /* 3 floats per vertex (optional) */
    uint32_t* indices;      /* 3 indices per triangle */
    int       vertex_count;
    int       index_count;
    /* GPU VRAM buffers (0 when using client-side fallback) */
    GLuint    vbo_pos;
    GLuint    vbo_nrm;
    GLuint    ebo_idx;
    /* Runtime animation pose offset (updated by si_anim_update) */
    SiVec3    anim_pos;
    SiVec3    anim_scale;
} SiModelData;

#define SI_MAX_ANIM_FRAMES 128

typedef struct {
    int    frame_count;
    SiVec3 pos_frames[SI_MAX_ANIM_FRAMES];
    SiVec3 scale_frames[SI_MAX_ANIM_FRAMES];
    bool   has_pos;
    bool   has_scale;
} SiAnimClipData;

typedef struct {
    SiAnimClipData* clips;
    int             clip_count;
} SiAnimSetData;

SiTextureData*  si_res_get_texture_ptr(SiHandle handle);
SiModelData*    si_res_get_model_ptr(SiHandle handle);
SiAnimClipData* si_res_get_anim_ptr(SiHandle handle, int anim_idx);

#endif /* SI_ENGINE_RESOURCES_INTERNAL_H */
