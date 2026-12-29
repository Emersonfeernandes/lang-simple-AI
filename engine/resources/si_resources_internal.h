#ifndef SI_ENGINE_RESOURCES_INTERNAL_H
#define SI_ENGINE_RESOURCES_INTERNAL_H

#include "si_resources.h"
#include "../core/si_platform_internal.h"
#include <stdint.h>

#define SI_MAX_SUBMESHES   256
#define SI_MAX_BONES       96
#define SI_GROUND_GRID_RES 64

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
    int     index_offset;
    int     index_count;
    GLuint  gl_tex;
    SiColor base_color;
} SiSubMesh;

typedef struct {
    char    name[64];
    int16_t parent;
    float   inv_bind[16]; /* column-major 4x4 */
    float   rest_t[3];
    float   rest_r[4];    /* xyzw quaternion */
    float   rest_s[3];
} SiBoneDef;

typedef struct {
    char      name[64];     /* Base filename without extension (for 3D Editor / diagnostics) */
    float*    positions;    /* Bind-pose positions (3 floats/vert) */
    float*    skinned_pos;  /* Deformed positions (3 floats/vert, if has_skin) */
    float*    normals;      /* 3 floats/vert */
    float*    texcoords;    /* 2 floats/vert */
    uint16_t* joints;       /* 4 bone indices/vert (CPU fallback) */
    float*    joints_f;     /* 4 float bone indices/vert (GLSL 1.20 GPU skinning) */
    float*    weights;      /* 4 bone weights/vert */
    uint32_t* indices;      /* 3 indices/triangle */
    int       vertex_count;
    int       index_count;

    /* Per-material submeshes */
    SiSubMesh submeshes[SI_MAX_SUBMESHES];
    int       submesh_count;

    /* Skeletal hierarchy (glTF skin) */
    bool      has_skin;
    bool      skin_ready;
    int       bone_count;
    float     armature_mat[16]; /* World transform of root bone's parent node */
    SiBoneDef bones[SI_MAX_BONES];
    float     skin_mats[SI_MAX_BONES * 16]; /* Latest bone palette for GPU skinning */

    /* GPU VRAM buffers */
    GLuint    vbo_pos;
    GLuint    vbo_nrm;
    GLuint    vbo_uv;
    GLuint    vbo_joints;
    GLuint    vbo_weights;
    GLuint    ebo_idx;

    /* Local-space bounding sphere (computed once at load for O(1) Frustum Culling) */
    SiVec3    bound_center;
    float     bound_radius;

    /* 2D Spatial Grid (XZ) of walkable upward-facing triangles for O(1) ground height queries */
    bool      has_ground_grid;
    float     ground_min_x;
    float     ground_min_z;
    float     ground_inv_cell_x;
    float     ground_inv_cell_z;
    int*      ground_cell_start; /* (SI_GROUND_GRID_RES * SI_GROUND_GRID_RES + 1) entries */
    uint32_t* ground_tris;       /* Triangle index (0 .. index_count/3 - 1) */
} SiModelData;

typedef struct {
    char   bone_name[64];
    float* pos_keys;   /* pos_count * 3 */
    int    pos_count;
    float* rot_keys;   /* rot_count * 4 (xyzw) */
    int    rot_count;
    float* scale_keys; /* scale_count * 3 */
    int    scale_count;
} SiAnimBoneTrack;

typedef struct {
    SiAnimBoneTrack* tracks;
    int              track_count;
    int              frame_count;
} SiAnimClipData;

typedef struct {
    SiAnimClipData* clips;
    int             clip_count;
} SiAnimSetData;

SiTextureData*  si_res_get_texture_ptr(SiHandle handle);
SiModelData*    si_res_get_model_ptr(SiHandle handle);
SiAnimClipData* si_res_get_anim_ptr(SiHandle handle, int anim_idx);

#endif /* SI_ENGINE_RESOURCES_INTERNAL_H */
