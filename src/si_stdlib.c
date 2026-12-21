#include "si_stdlib.h"
#include "si_simd.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#define STB_PERLIN_IMPLEMENTATION
#include "third_party/stb_perlin.h"
#define RPRAND_IMPLEMENTATION
#include "third_party/rprand.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD ((float)(M_PI / 180.0))
#define RAD2DEG ((float)(180.0 / M_PI))

/* ============================================================================
 * Static Signature Table for the Standard Library (.si Runtime API)
 * Used by the compiler for static type and arity validation.
 * ============================================================================ */

static const SiNativeSig k_stdlib_sigs[] = {
    /* Core */
    { "print",                    SI_TYPE_VOID,   -1, { SI_TYPE_VOID } },
    { "wait",                     SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },

    /* A. Math & Structural Types */
    { "vec2",                     SI_TYPE_VEC2,    2, { SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "vec2_add",                 SI_TYPE_VEC2,    2, { SI_TYPE_VEC2, SI_TYPE_VEC2 } },
    { "vec2_sub",                 SI_TYPE_VEC2,    2, { SI_TYPE_VEC2, SI_TYPE_VEC2 } },
    { "vec2_scale",               SI_TYPE_VEC2,    2, { SI_TYPE_VEC2, SI_TYPE_FLOAT } },
    { "vec2_length",              SI_TYPE_FLOAT,   1, { SI_TYPE_VEC2 } },
    { "vec2_normalize",           SI_TYPE_VEC2,    1, { SI_TYPE_VEC2 } },
    { "vec2_distance",            SI_TYPE_FLOAT,   2, { SI_TYPE_VEC2, SI_TYPE_VEC2 } },
    { "vec2_dot",                 SI_TYPE_FLOAT,   2, { SI_TYPE_VEC2, SI_TYPE_VEC2 } },

    { "vec3",                     SI_TYPE_VEC3,    3, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "vec3_add",                 SI_TYPE_VEC3,    2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },
    { "vec3_sub",                 SI_TYPE_VEC3,    2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },
    { "vec3_scale",               SI_TYPE_VEC3,    2, { SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "vec3_length",              SI_TYPE_FLOAT,   1, { SI_TYPE_VEC3 } },
    { "vec3_normalize",           SI_TYPE_VEC3,    1, { SI_TYPE_VEC3 } },
    { "vec3_distance",            SI_TYPE_FLOAT,   2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },
    { "vec3_dot",                 SI_TYPE_FLOAT,   2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },
    { "vec3_cross",               SI_TYPE_VEC3,    2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },
    { "vec3_lerp",                SI_TYPE_VEC3,    3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },

    { "quat",                     SI_TYPE_QUAT,    4, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "quat_euler",               SI_TYPE_QUAT,    3, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "quat_to_euler",            SI_TYPE_VEC3,    1, { SI_TYPE_QUAT } },
    { "quat_slerp",               SI_TYPE_QUAT,    3, { SI_TYPE_QUAT, SI_TYPE_QUAT, SI_TYPE_FLOAT } },
    { "quat_look_rotation",       SI_TYPE_QUAT,    2, { SI_TYPE_VEC3, SI_TYPE_VEC3 } },

    { "color",                    SI_TYPE_COLOR,   4, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "color_lerp",               SI_TYPE_COLOR,   3, { SI_TYPE_COLOR, SI_TYPE_COLOR, SI_TYPE_FLOAT } },

    /* B. Math Utilities */
    { "math_clamp",               SI_TYPE_FLOAT,   3, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_lerp",                SI_TYPE_FLOAT,   3, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_sin",                 SI_TYPE_FLOAT,   1, { SI_TYPE_FLOAT } },
    { "math_cos",                 SI_TYPE_FLOAT,   1, { SI_TYPE_FLOAT } },
    { "math_atan2",               SI_TYPE_FLOAT,   2, { SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_abs",                 SI_TYPE_FLOAT,   1, { SI_TYPE_FLOAT } },
    { "math_sqrt",                SI_TYPE_FLOAT,   1, { SI_TYPE_FLOAT } },
    { "math_min",                 SI_TYPE_FLOAT,   2, { SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_max",                 SI_TYPE_FLOAT,   2, { SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_random_range",        SI_TYPE_FLOAT,   2, { SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "math_random_seed",         SI_TYPE_VOID,    1, { SI_TYPE_INT } },
    { "math_perlin",              SI_TYPE_FLOAT,   3, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },

    /* C. Time */
    { "time_delta",               SI_TYPE_FLOAT,   0, { SI_TYPE_VOID } },
    { "time_elapsed",             SI_TYPE_FLOAT,   0, { SI_TYPE_VOID } },
    { "time_scale",               SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },

    /* D. Entities & Lifecycle */
    { "entity_spawn",             SI_TYPE_ENTITY,  3, { SI_TYPE_STR, SI_TYPE_VEC3, SI_TYPE_QUAT } },
    { "entity_destroy",           SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_FLOAT } },
    { "entity_find",              SI_TYPE_ENTITY,  1, { SI_TYPE_STR } },
    { "entity_is_valid",          SI_TYPE_BOOL,    1, { SI_TYPE_ENTITY } },
    { "entity_set_active",        SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_BOOL } },
    { "entity_set_color",         SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_COLOR } },
    { "entity_get_tag",           SI_TYPE_STR,     1, { SI_TYPE_ENTITY } },
    { "entity_has_tag",           SI_TYPE_BOOL,    2, { SI_TYPE_ENTITY, SI_TYPE_STR } },

    /* E. Spatial Transform & Hierarchy */
    { "transform_get_pos",        SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "transform_set_pos",        SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "transform_get_rot",        SI_TYPE_QUAT,    1, { SI_TYPE_ENTITY } },
    { "transform_set_rot",        SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_QUAT } },
    { "transform_get_scale",      SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "transform_set_scale",      SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "transform_translate",      SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "transform_rotate",         SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "transform_look_at",        SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "transform_get_forward",    SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "transform_get_right",      SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "transform_set_parent",     SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_ENTITY } },

    /* F. Physics, Collision & Raycasting */
    { "physics_add_force",        SI_TYPE_VOID,    3, { SI_TYPE_ENTITY, SI_TYPE_VEC3, SI_TYPE_INT } },
    { "physics_set_velocity",     SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "physics_get_velocity",     SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "physics_raycast",          SI_TYPE_BOOL,    3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_raycast_entity",   SI_TYPE_ENTITY,  3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_raycast_point",    SI_TYPE_VEC3,    3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_overlap_sphere",   SI_TYPE_INT,     2, { SI_TYPE_VEC3, SI_TYPE_FLOAT } },

    /* G. Input */
    { "input_key_down",           SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_key_pressed",        SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_key_released",       SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_get_axis",           SI_TYPE_FLOAT,   1, { SI_TYPE_STR } },
    { "input_mouse_pos",          SI_TYPE_VEC2,    0, { SI_TYPE_VOID } },
    { "input_mouse_button",       SI_TYPE_BOOL,    1, { SI_TYPE_INT } },

    /* H. Camera & Projection */
    { "camera_set_pos",           SI_TYPE_VOID,    1, { SI_TYPE_VEC3 } },
    { "camera_set_target",        SI_TYPE_VOID,    1, { SI_TYPE_VEC3 } },
    { "camera_set_fov",           SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },
    { "camera_screen_to_world_ray", SI_TYPE_VEC3,  1, { SI_TYPE_VEC2 } },
    { "camera_world_to_screen",   SI_TYPE_VEC2,    1, { SI_TYPE_VEC3 } },

    /* I. Audio */
    { "audio_play_2d",            SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "audio_play_3d",            SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "audio_play_music",         SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_FLOAT, SI_TYPE_BOOL } },
    { "audio_stop_music",         SI_TYPE_VOID,    0, { SI_TYPE_VOID } },

    /* J. Scenes & Diagnostics */
    { "scene_load",               SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "scene_get_current",        SI_TYPE_STR,     0, { SI_TYPE_VOID } },
    { "debug_log",                SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_warn",               SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_error",              SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_draw_line",          SI_TYPE_VOID,    4, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_COLOR, SI_TYPE_FLOAT } },

    /* K. Cooperative Script Control (SiScheduler) */
    { "script_run",               SI_TYPE_INT,     1, { SI_TYPE_STR } },
    { "script_stop",              SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "script_count",             SI_TYPE_INT,     0, { SI_TYPE_VOID } },

    /* L. Event Bus (SiEventBus) */
    { "event_on",                 SI_TYPE_BOOL,    2, { SI_TYPE_STR, SI_TYPE_STR } },
    { "event_off",                SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "event_emit",               SI_TYPE_VOID,   -1, { SI_TYPE_STR } },

    /* M. Window, Extended Input, Resources, 2D & 3D (via SiGfxBackend) */
    { "window_set_size",              SI_TYPE_VOID,  2, { SI_TYPE_INT, SI_TYPE_INT } },
    { "window_set_title",             SI_TYPE_VOID,  1, { SI_TYPE_STR } },
    { "input_mouse_wheel",            SI_TYPE_FLOAT, 0, { SI_TYPE_VOID } },
    { "input_gamepad_available",      SI_TYPE_BOOL,  1, { SI_TYPE_INT } },
    { "input_gamepad_button_pressed", SI_TYPE_BOOL,  2, { SI_TYPE_INT, SI_TYPE_INT } },
    { "input_gamepad_axis",           SI_TYPE_FLOAT, 2, { SI_TYPE_INT, SI_TYPE_INT } },
    { "image_load",                   SI_TYPE_INT,   1, { SI_TYPE_STR } },
    { "image_unload",                 SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "texture_load",                 SI_TYPE_INT,   1, { SI_TYPE_STR } },
    { "texture_from_image",           SI_TYPE_INT,   1, { SI_TYPE_INT } },
    { "texture_unload",               SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "draw_texture",                 SI_TYPE_VOID,  4, { SI_TYPE_INT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "draw_texture_ex",              SI_TYPE_VOID,  5, { SI_TYPE_INT, SI_TYPE_VEC2, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "draw_rect",                    SI_TYPE_VOID,  5, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "draw_circle",                  SI_TYPE_VOID,  4, { SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "model_load",                   SI_TYPE_INT,   1, { SI_TYPE_STR } },
    { "model_unload",                 SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "model_draw",                   SI_TYPE_VOID,  4, { SI_TYPE_INT, SI_TYPE_VEC3, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "model_draw_ex",                SI_TYPE_VOID,  6, { SI_TYPE_INT, SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT, SI_TYPE_VEC3, SI_TYPE_COLOR } },
    { "anim_load",                    SI_TYPE_INT,   1, { SI_TYPE_STR } },
    { "anim_unload",                  SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "anim_update",                  SI_TYPE_VOID,  4, { SI_TYPE_INT, SI_TYPE_INT, SI_TYPE_INT, SI_TYPE_INT } },
    { "anim_is_valid",                SI_TYPE_BOOL,  3, { SI_TYPE_INT, SI_TYPE_INT, SI_TYPE_INT } },
    { "shader_load",                  SI_TYPE_INT,   2, { SI_TYPE_STR, SI_TYPE_STR } },
    { "shader_unload",                SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "shader_begin",                 SI_TYPE_VOID,  1, { SI_TYPE_INT } },
    { "shader_end",                   SI_TYPE_VOID,  0, { SI_TYPE_VOID } },
    { "shader_set_float",             SI_TYPE_VOID,  3, { SI_TYPE_INT, SI_TYPE_STR, SI_TYPE_FLOAT } },
    { "shader_set_vec3",              SI_TYPE_VOID,  3, { SI_TYPE_INT, SI_TYPE_STR, SI_TYPE_VEC3 } },
    { "entity_find_with_tag",         SI_TYPE_ENTITY, 1, { SI_TYPE_STR } },
    { "entity_count_with_tag",        SI_TYPE_INT,    1, { SI_TYPE_STR } },
    { "entity_add_component",         SI_TYPE_INT,    2, { SI_TYPE_ENTITY, SI_TYPE_STR } },
    { "entity_get_component",         SI_TYPE_INT,    2, { SI_TYPE_ENTITY, SI_TYPE_STR } },

    /* N. 2D/3D Best-of-Breed (Pygame + Unity 6 + Godot 4 — Zero Malloc) */
    { "window_clear",                 SI_TYPE_VOID,   1, { SI_TYPE_COLOR } },
    { "window_get_width",             SI_TYPE_INT,    0, { SI_TYPE_VOID } },
    { "window_get_height",            SI_TYPE_INT,    0, { SI_TYPE_VOID } },
    { "window_get_full",              SI_TYPE_VOID,   0, { SI_TYPE_VOID } },
    { "scene_set_mode_2d",            SI_TYPE_VOID,   1, { SI_TYPE_BOOL } },
    { "camera2d_set",                 SI_TYPE_VOID,   2, { SI_TYPE_VEC2, SI_TYPE_FLOAT } },
    { "texture_set_filter",           SI_TYPE_VOID,   2, { SI_TYPE_INT, SI_TYPE_BOOL } },
    { "texture_get_size",             SI_TYPE_VEC2,   1, { SI_TYPE_INT } },
    { "draw_texture_rec",             SI_TYPE_VOID,   5, { SI_TYPE_INT, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_COLOR } },
    { "draw_texture_pro",             SI_TYPE_VOID,   6, { SI_TYPE_INT, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_COLOR } },
    { "draw_line_2d",                 SI_TYPE_VOID,   4, { SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_FLOAT, SI_TYPE_COLOR } },
    { "draw_text",                    SI_TYPE_VOID,   5, { SI_TYPE_STR, SI_TYPE_FLOAT, SI_TYPE_FLOAT, SI_TYPE_INT, SI_TYPE_COLOR } },
    { "collide_rect_2d",              SI_TYPE_BOOL,   4, { SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2 } },
    { "collide_point_rect_2d",        SI_TYPE_BOOL,   3, { SI_TYPE_VEC2, SI_TYPE_VEC2, SI_TYPE_VEC2 } },
    { "collide_circle_2d",            SI_TYPE_BOOL,   4, { SI_TYPE_VEC2, SI_TYPE_FLOAT, SI_TYPE_VEC2, SI_TYPE_FLOAT } },
    { "light_set_dir",                SI_TYPE_VOID,   3, { SI_TYPE_VEC3, SI_TYPE_COLOR, SI_TYPE_FLOAT } },
    { "light_set_ambient",            SI_TYPE_VOID,   1, { SI_TYPE_COLOR } },
    { "physics_check_sphere",         SI_TYPE_BOOL,   2, { SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_move_and_slide",       SI_TYPE_BOOL,   2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "audio_pause_music",            SI_TYPE_VOID,   0, { SI_TYPE_VOID } },
    { "audio_resume_music",           SI_TYPE_VOID,   0, { SI_TYPE_VOID } },
    { "audio_set_music_volume",       SI_TYPE_VOID,   1, { SI_TYPE_FLOAT } },
    { "audio_is_music_playing",       SI_TYPE_BOOL,   0, { SI_TYPE_VOID } }
};

const SiNativeSig* si_stdlib_lookup_sig(const char* name, uint32_t name_len) {
    size_t count = sizeof(k_stdlib_sigs) / sizeof(k_stdlib_sigs[0]);
    for (size_t i = 0; i < count; i++) {
        if (strlen(k_stdlib_sigs[i].name) == name_len &&
            memcmp(k_stdlib_sigs[i].name, name, name_len) == 0) {
            return &k_stdlib_sigs[i];
        }
    }
    return NULL;
}

/* ============================================================================
 * Internal Helpers (Math, Handles, and Context Access)
 * ============================================================================ */

static inline float arg_f(const SiValue* v) {
    return (v->type == SI_TYPE_FLOAT) ? (float)v->as.f : (float)v->as.i;
}

static inline int64_t arg_i(const SiValue* v) {
    return (v->type == SI_TYPE_INT) ? v->as.i : (int64_t)v->as.f;
}

static inline SiEngineContext* get_ctx(SiVM* vm) {
    return (SiEngineContext*)vm->user_data;
}

static inline SiHandle make_handle(uint16_t index, uint16_t gen) {
    return ((uint32_t)gen << 16) | (uint32_t)(index + 1U);
}

static SiEntitySlot* resolve_entity(SiEngineContext* ctx, SiHandle h) {
    if (!ctx || h == SI_HANDLE_NULL) return NULL;
    uint16_t idx = (uint16_t)((h & 0xFFFFU) - 1U);
    uint16_t gen = (uint16_t)(h >> 16);
    if (idx >= SI_ENGINE_MAX_ENTITIES) return NULL;
    SiEntitySlot* slot = &ctx->entities[idx];
    if (!slot->occupied || slot->generation != gen) return NULL;
    return slot;
}

/* Vector and Quaternion Math (backed by portable 128-bit SIMD in si_simd.h) */
static inline SiVec3 v3_sub(SiVec3 a, SiVec3 b)   { return si_simd_vec3_sub(a, b); }
static inline float  v3_dot(SiVec3 a, SiVec3 b)   { return si_simd_vec3_dot(a, b); }
static inline SiVec3 v3_cross(SiVec3 a, SiVec3 b) { return si_simd_vec3_cross(a, b); }
static inline float  v3_len(SiVec3 v)             { return si_simd_vec3_length(v); }
static inline SiVec3 v3_norm(SiVec3 v)            { return si_simd_vec3_normalize(v); }
static inline SiQuat q_norm(SiQuat q)             { return si_simd_quat_norm(q); }
static inline SiQuat q_mul(SiQuat a, SiQuat b)    { return si_simd_quat_mul(a, b); }

static SiQuat q_from_euler_deg(float pitch_deg, float yaw_deg, float roll_deg) {
    float p = pitch_deg * DEG2RAD * 0.5f;
    float y = yaw_deg   * DEG2RAD * 0.5f;
    float r = roll_deg  * DEG2RAD * 0.5f;

    float sp = sinf(p), cp = cosf(p);
    float sy = sinf(y), cy = cosf(y);
    float sr = sinf(r), cr = cosf(r);

    SiQuat q;
    q.x = cy * sp * cr + sy * cp * sr;
    q.y = sy * cp * cr - cy * sp * sr;
    q.z = cy * cp * sr - sy * sp * cr;
    q.w = cy * cp * cr + sy * sp * sr;
    return q_norm(q);
}

static SiVec3 q_to_euler_deg(SiQuat q) {
    q = q_norm(q);
    float sinp = 2.0f * (q.w * q.x - q.y * q.z);
    float pitch;
    if (fabsf(sinp) >= 1.0f) {
        pitch = copysignf((float)(M_PI / 2.0), sinp);
    } else {
        pitch = asinf(sinp);
    }

    float siny = 2.0f * (q.w * q.y + q.z * q.x);
    float cosy = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    float yaw = atan2f(siny, cosy);

    float sinr = 2.0f * (q.w * q.z + q.x * q.y);
    float cosr = 1.0f - 2.0f * (q.x * q.x + q.z * q.z);
    float roll = atan2f(sinr, cosr);

    SiVec3 res = { pitch * RAD2DEG, yaw * RAD2DEG, roll * RAD2DEG };
    return res;
}

static inline SiVec3 q_rotate_vec3(SiQuat q, SiVec3 v) {
    return si_simd_quat_rotate_vec3(q, v);
}

static SiQuat q_look_rotation(SiVec3 forward, SiVec3 up) {
    SiVec3 f = v3_norm(forward);
    if (v3_len(f) < 1e-6f) {
        SiQuat id = { 0.0f, 0.0f, 0.0f, 1.0f };
        return id;
    }
    SiVec3 r = v3_norm(v3_cross(up, f));
    if (v3_len(r) < 1e-6f) {
        SiVec3 fallback_up = { 1.0f, 0.0f, 0.0f };
        r = v3_norm(v3_cross(fallback_up, f));
    }
    SiVec3 u = v3_cross(f, r);

    /* Convert orthonormal basis matrix [r, u, f] to quaternion */
    float trace = r.x + u.y + f.z;
    SiQuat q;
    if (trace > 0.0f) {
        float s = 0.5f / sqrtf(trace + 1.0f);
        q.w = 0.25f / s;
        q.x = (u.z - f.y) * s;
        q.y = (f.x - r.z) * s;
        q.z = (r.y - u.x) * s;
    } else if (r.x > u.y && r.x > f.z) {
        float s = 2.0f * sqrtf(1.0f + r.x - u.y - f.z);
        q.w = (u.z - f.y) / s;
        q.x = 0.25f * s;
        q.y = (u.x + r.y) / s;
        q.z = (f.x + r.z) / s;
    } else if (u.y > f.z) {
        float s = 2.0f * sqrtf(1.0f + u.y - r.x - f.z);
        q.w = (f.x - r.z) / s;
        q.x = (u.x + r.y) / s;
        q.y = 0.25f * s;
        q.z = (f.y + u.z) / s;
    } else {
        float s = 2.0f * sqrtf(1.0f + f.z - r.x - u.y);
        q.w = (r.y - u.x) / s;
        q.x = (f.x + r.z) / s;
        q.y = (f.y + u.z) / s;
        q.z = 0.25f * s;
    }
    return q_norm(q);
}

SiVec3 si_quat_rotate_vec3(SiQuat q, SiVec3 v) {
    return q_rotate_vec3(q, v);
}

SiEntitySlot* si_engine_get_entity(SiEngineContext* ctx, SiHandle handle) {
    return resolve_entity(ctx, handle);
}

SiVec3 si_engine_get_world_pos(SiEngineContext* ctx, SiHandle handle) {
    SiEntitySlot* e = resolve_entity(ctx, handle);
    if (!e) return (SiVec3){ 0.0f, 0.0f, 0.0f };

    SiVec3 pos = e->pos;
    if (e->parent != SI_HANDLE_NULL) {
        SiEntitySlot* parent = resolve_entity(ctx, e->parent);
        if (parent) {
            SiVec3 rotated = q_rotate_vec3(parent->rot, pos);
            SiVec3 ppos = si_engine_get_world_pos(ctx, e->parent);
            pos.x = ppos.x + rotated.x;
            pos.y = ppos.y + rotated.y;
            pos.z = ppos.z + rotated.z;
        }
    }
    return pos;
}

/* ============================================================================
 * SiEngineContext Lifecycle (Zero malloc)
 * ============================================================================ */

void si_engine_init(SiEngineContext* ctx) {
    memset(ctx, 0, sizeof(SiEngineContext));
    ctx->time_scale    = 1.0f;
    ctx->rng_state     = 0x12345678U;
    ctx->cam_pos       = (SiVec3){ 0.0f, 12.0f, 18.0f };
    ctx->cam_target    = (SiVec3){ 0.0f, 0.0f, 0.0f };
    ctx->cam_fov       = 45.0f;
    ctx->screen_width  = 1280.0f;
    ctx->screen_height = 720.0f;
    ctx->headless_log  = true;
    ctx->physics       = si_physics_default_backend();
    snprintf(ctx->current_scene, sizeof(ctx->current_scene), "MainScene");
}

void si_engine_set_physics(SiEngineContext* ctx, SiPhysicsBackend backend) {
    if (!ctx) return;
    ctx->physics = backend;
}

void si_engine_update(SiEngineContext* ctx, float raw_delta_time) {
    if (!ctx) return;
    float dt = raw_delta_time * ctx->time_scale;
    ctx->delta_time = dt;
    ctx->elapsed_time += dt;

    /* Advance simulation in the active physics backend (default, JoltC, ODE, or Box2D) */
    if (ctx->physics.step) {
        ctx->physics.step(ctx, ctx->physics.user_data, dt);
    }

    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied) continue;

        /* Delayed scheduled destruction */
        if (e->pending_destroy) {
            e->destroy_timer -= dt;
            if (e->destroy_timer <= 0.0f) {
                SiHandle h = make_handle(i, e->generation);
                if (ctx->physics.on_entity_destroy) {
                    ctx->physics.on_entity_destroy(ctx, ctx->physics.user_data, h);
                }
                e->occupied = false;
                e->active = false;
                e->pending_destroy = false;
                e->generation++;
                if (e->generation == 0) e->generation = 1;
            }
        }
    }

    /* Update 3D visual debug line timers */
    for (int i = 0; i < ctx->debug_line_count; ) {
        ctx->debug_lines[i].time_left -= dt;
        if (ctx->debug_lines[i].time_left <= 0.0f) {
            ctx->debug_lines[i] = ctx->debug_lines[--ctx->debug_line_count];
        } else {
            i++;
        }
    }
}

SiHandle si_engine_create_entity(SiEngineContext* ctx, const char* name,
                                 const char* tag, SiVec3 pos, SiQuat rot) {
    if (!ctx) return SI_HANDLE_NULL;
    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied) {
            e->occupied = true;
            e->active = true;
            if (e->generation == 0) e->generation = 1;
            snprintf(e->name, sizeof(e->name), "%s", name ? name : "Entity");
            snprintf(e->tag, sizeof(e->tag), "%s", tag ? tag : "default");
            e->pos = pos;
            e->rot = q_norm(rot);
            e->scale = (SiVec3){ 1.0f, 1.0f, 1.0f };
            e->velocity = (SiVec3){ 0.0f, 0.0f, 0.0f };
            e->tint = (SiColor){ 0.9f, 0.16f, 0.22f, 1.0f };
            e->radius = 1.0f;
            e->parent = SI_HANDLE_NULL;
            e->pending_destroy = false;
            e->destroy_timer = 0.0f;
            SiHandle h = make_handle(i, e->generation);
            if (ctx->physics.on_entity_spawn) {
                ctx->physics.on_entity_spawn(ctx, ctx->physics.user_data, h);
            }
            return h;
        }
    }
    return SI_HANDLE_NULL;
}

/* ============================================================================
 * A. Math & Structural Types (vec2, vec3, quat, color)
 * ============================================================================ */

static SiValue nat_vec2(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_vec2(arg_f(&argv[0]), arg_f(&argv[1]));
}

static SiValue nat_vec2_add(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_vec2(argv[0].as.v2.x + argv[1].as.v2.x,
                       argv[0].as.v2.y + argv[1].as.v2.y);
}

static SiValue nat_vec2_sub(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_vec2(argv[0].as.v2.x - argv[1].as.v2.x,
                       argv[0].as.v2.y - argv[1].as.v2.y);
}

static SiValue nat_vec2_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float s = arg_f(&argv[1]);
    return si_val_vec2(argv[0].as.v2.x * s, argv[0].as.v2.y * s);
}

static SiValue nat_vec2_length(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec2 v = argv[0].as.v2;
    return si_val_float(sqrtf(v.x * v.x + v.y * v.y));
}

static SiValue nat_vec2_normalize(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec2 v = argv[0].as.v2;
    float len = sqrtf(v.x * v.x + v.y * v.y);
    if (len < 1e-6f) return si_val_vec2(0.0f, 0.0f);
    return si_val_vec2(v.x / len, v.y / len);
}

static SiValue nat_vec2_distance(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float dx = argv[0].as.v2.x - argv[1].as.v2.x;
    float dy = argv[0].as.v2.y - argv[1].as.v2.y;
    return si_val_float(sqrtf(dx * dx + dy * dy));
}

static SiValue nat_vec2_dot(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(argv[0].as.v2.x * argv[1].as.v2.x +
                        argv[0].as.v2.y * argv[1].as.v2.y);
}

static SiValue nat_vec3(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_vec3(arg_f(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]));
}

static SiValue nat_vec3_add(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_add(argv[0].as.v3, argv[1].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_sub(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_sub(argv[0].as.v3, argv[1].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_scale(argv[0].as.v3, arg_f(&argv[1]));
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_length(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(si_simd_vec3_length(argv[0].as.v3));
}

static SiValue nat_vec3_normalize(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_normalize(argv[0].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_distance(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(si_simd_vec3_distance(argv[0].as.v3, argv[1].as.v3));
}

static SiValue nat_vec3_dot(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(si_simd_vec3_dot(argv[0].as.v3, argv[1].as.v3));
}

static SiValue nat_vec3_cross(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_cross(argv[0].as.v3, argv[1].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_lerp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = si_simd_vec3_lerp(argv[0].as.v3, argv[1].as.v3, arg_f(&argv[2]));
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_quat(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_quat(arg_f(&argv[0]), arg_f(&argv[1]),
                       arg_f(&argv[2]), arg_f(&argv[3]));
}

static SiValue nat_quat_euler(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiQuat q = q_from_euler_deg(arg_f(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]));
    return si_val_quat(q.x, q.y, q.z, q.w);
}

static SiValue nat_quat_to_euler(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 e = q_to_euler_deg(argv[0].as.q);
    return si_val_vec3(e.x, e.y, e.z);
}

static SiValue nat_quat_slerp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiQuat a = q_norm(argv[0].as.q);
    SiQuat b = q_norm(argv[1].as.q);
    float t = arg_f(&argv[2]);

    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (dot < 0.0f) {
        dot = -dot;
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    }

    SiQuat r;
    if (dot > 0.9995f) {
        r.x = a.x + (b.x - a.x) * t;
        r.y = a.y + (b.y - a.y) * t;
        r.z = a.z + (b.z - a.z) * t;
        r.w = a.w + (b.w - a.w) * t;
        r = q_norm(r);
    } else {
        float theta_0 = acosf(dot);
        float theta = theta_0 * t;
        float sin_theta = sinf(theta);
        float sin_theta_0 = sinf(theta_0);
        float s0 = cosf(theta) - dot * sin_theta / sin_theta_0;
        float s1 = sin_theta / sin_theta_0;
        r.x = a.x * s0 + b.x * s1;
        r.y = a.y * s0 + b.y * s1;
        r.z = a.z * s0 + b.z * s1;
        r.w = a.w * s0 + b.w * s1;
    }
    return si_val_quat(r.x, r.y, r.z, r.w);
}

static SiValue nat_quat_look_rotation(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiQuat q = q_look_rotation(argv[0].as.v3, argv[1].as.v3);
    return si_val_quat(q.x, q.y, q.z, q.w);
}

static SiValue nat_color(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_color(arg_f(&argv[0]), arg_f(&argv[1]),
                        arg_f(&argv[2]), arg_f(&argv[3]));
}

static SiValue nat_color_lerp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiColor r = si_simd_color_lerp(argv[0].as.c, argv[1].as.c, arg_f(&argv[2]));
    return si_val_color(r.r, r.g, r.b, r.a);
}

/* ============================================================================
 * B. Math Utilities (math_*)
 * ============================================================================ */

static SiValue nat_math_clamp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float val = arg_f(&argv[0]), mn = arg_f(&argv[1]), mx = arg_f(&argv[2]);
    if (val < mn) val = mn;
    if (val > mx) val = mx;
    return si_val_float(val);
}

static SiValue nat_math_lerp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float a = arg_f(&argv[0]), b = arg_f(&argv[1]), t = arg_f(&argv[2]);
    return si_val_float(a + (b - a) * t);
}

static SiValue nat_math_sin(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(sinf(arg_f(&argv[0])));
}

static SiValue nat_math_cos(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(cosf(arg_f(&argv[0])));
}

static SiValue nat_math_atan2(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(atan2f(arg_f(&argv[0]), arg_f(&argv[1])));
}

static SiValue nat_math_abs(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(fabsf(arg_f(&argv[0])));
}

static SiValue nat_math_sqrt(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float v = arg_f(&argv[0]);
    return si_val_float(v > 0.0f ? sqrtf(v) : 0.0f);
}

static SiValue nat_math_min(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float a = arg_f(&argv[0]), b = arg_f(&argv[1]);
    return si_val_float(a < b ? a : b);
}

static SiValue nat_math_max(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float a = arg_f(&argv[0]), b = arg_f(&argv[1]);
    return si_val_float(a > b ? a : b);
}

static SiValue nat_math_random_range(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    uint32_t raw = (uint32_t)rprand_get_value_raw();
    float norm = (float)(raw & 0x00FFFFFFU) / (float)0x01000000U;
    float mn = arg_f(&argv[0]), mx = arg_f(&argv[1]);
    return si_val_float(mn + (mx - mn) * norm);
}

static SiValue nat_math_random_seed(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    rprand_set_seed((unsigned long long)(uint64_t)argv[0].as.i);
    return si_val_void();
}

static SiValue nat_math_perlin(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(stb_perlin_noise3(arg_f(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]), 0, 0, 0));
}

/* ============================================================================
 * C. Time (time_*)
 * ============================================================================ */

static SiValue nat_time_delta(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_float(ctx ? ctx->delta_time : 0.016f);
}

static SiValue nat_time_elapsed(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_float(ctx ? ctx->elapsed_time : 0.0f);
}

static SiValue nat_time_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) {
        float s = arg_f(&argv[0]);
        ctx->time_scale = s < 0.0f ? 0.0f : s;
    }
    return si_val_void();
}

/* ============================================================================
 * D. Entities & Lifecycle (entity_*)
 * ============================================================================ */

static SiValue nat_entity_spawn(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* prefab = argv[0].as.s ? argv[0].as.s : "Prefab";
    SiHandle h = si_engine_create_entity(ctx, prefab, prefab, argv[1].as.v3, argv[2].as.q);
    return si_val_entity(h);
}

static SiValue nat_entity_destroy(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiHandle h = argv[0].as.handle;
    SiEntitySlot* e = resolve_entity(ctx, h);
    if (e) {
        float delay = arg_f(&argv[1]);
        if (delay <= 0.0f) {
            if (ctx && ctx->physics.on_entity_destroy) {
                ctx->physics.on_entity_destroy(ctx, ctx->physics.user_data, h);
            }
            e->occupied = false;
            e->active = false;
            e->generation++;
            if (e->generation == 0) e->generation = 1;
        } else {
            e->pending_destroy = true;
            e->destroy_timer = delay;
        }
    }
    return si_val_void();
}

static SiValue nat_entity_find(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* name = argv[0].as.s;
    if (!ctx || !name) return si_val_entity(SI_HANDLE_NULL);

    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        if (ctx->entities[i].occupied && ctx->entities[i].active &&
            strcmp(ctx->entities[i].name, name) == 0) {
            return si_val_entity(make_handle(i, ctx->entities[i].generation));
        }
    }
    return si_val_entity(SI_HANDLE_NULL);
}

static SiValue nat_entity_is_valid(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    return si_val_bool(resolve_entity(get_ctx(vm), argv[0].as.handle) != NULL);
}

static SiValue nat_entity_set_active(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) e->active = argv[1].as.b;
    return si_val_void();
}

static SiValue nat_entity_set_color(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) e->tint = argv[1].as.c;
    return si_val_void();
}

static SiValue nat_entity_get_tag(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    return si_val_str(e ? e->tag : "");
}

static SiValue nat_entity_has_tag(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    const char* tag = argv[1].as.s;
    return si_val_bool(e && tag && strcmp(e->tag, tag) == 0);
}

/* ============================================================================
 * E. Spatial Transform & Hierarchy (transform_*)
 * ============================================================================ */

static SiValue nat_transform_get_pos(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (!e) return si_val_vec3(0.0f, 0.0f, 0.0f);
    return si_val_vec3(e->pos.x, e->pos.y, e->pos.z);
}

static SiValue nat_transform_set_pos(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) e->pos = argv[1].as.v3;
    return si_val_void();
}

static SiValue nat_transform_get_rot(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (!e) return si_val_quat(0.0f, 0.0f, 0.0f, 1.0f);
    return si_val_quat(e->rot.x, e->rot.y, e->rot.z, e->rot.w);
}

static SiValue nat_transform_set_rot(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) e->rot = q_norm(argv[1].as.q);
    return si_val_void();
}

static SiValue nat_transform_get_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (!e) return si_val_vec3(1.0f, 1.0f, 1.0f);
    return si_val_vec3(e->scale.x, e->scale.y, e->scale.z);
}

static SiValue nat_transform_set_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) e->scale = argv[1].as.v3;
    return si_val_void();
}

static SiValue nat_transform_translate(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) {
        e->pos.x += argv[1].as.v3.x;
        e->pos.y += argv[1].as.v3.y;
        e->pos.z += argv[1].as.v3.z;
    }
    return si_val_void();
}

static SiValue nat_transform_rotate(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) {
        SiVec3 deg = argv[1].as.v3;
        SiQuat delta = q_from_euler_deg(deg.x, deg.y, deg.z);
        e->rot = q_norm(q_mul(e->rot, delta));
    }
    return si_val_void();
}

static SiValue nat_transform_look_at(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (e) {
        SiVec3 dir = v3_sub(argv[1].as.v3, e->pos);
        SiVec3 up = { 0.0f, 1.0f, 0.0f };
        e->rot = q_look_rotation(dir, up);
    }
    return si_val_void();
}

static SiValue nat_transform_get_forward(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (!e) return si_val_vec3(0.0f, 0.0f, 1.0f);
    SiVec3 f = v3_norm(q_rotate_vec3(e->rot, (SiVec3){ 0.0f, 0.0f, 1.0f }));
    return si_val_vec3(f.x, f.y, f.z);
}

static SiValue nat_transform_get_right(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* e = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (!e) return si_val_vec3(1.0f, 0.0f, 0.0f);
    SiVec3 r = v3_norm(q_rotate_vec3(e->rot, (SiVec3){ 1.0f, 0.0f, 0.0f }));
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_transform_set_parent(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEntitySlot* child = resolve_entity(get_ctx(vm), argv[0].as.handle);
    if (child) child->parent = argv[1].as.handle;
    return si_val_void();
}

/* ============================================================================
 * F. Physics, Collision & Raycasting (Dispatched via pluggable SiPhysicsBackend)
 * ============================================================================ */

static SiValue nat_physics_add_force(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->physics.add_force) {
        ctx->physics.add_force(ctx, ctx->physics.user_data,
                               argv[0].as.handle, argv[1].as.v3, (int)arg_i(&argv[2]));
    }
    return si_val_void();
}

static SiValue nat_physics_set_velocity(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->physics.set_velocity) {
        ctx->physics.set_velocity(ctx, ctx->physics.user_data,
                                  argv[0].as.handle, argv[1].as.v3);
    }
    return si_val_void();
}

static SiValue nat_physics_get_velocity(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->physics.get_velocity) {
        SiVec3 v = ctx->physics.get_velocity(ctx, ctx->physics.user_data, argv[0].as.handle);
        return si_val_vec3(v.x, v.y, v.z);
    }
    return si_val_vec3(0.0f, 0.0f, 0.0f);
}

static SiValue nat_physics_raycast(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    bool hit = false;
    if (ctx && ctx->physics.raycast) {
        hit = ctx->physics.raycast(ctx, ctx->physics.user_data,
                                   argv[0].as.v3, argv[1].as.v3, arg_f(&argv[2]), NULL, NULL);
    }
    return si_val_bool(hit);
}

static SiValue nat_physics_raycast_entity(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiHandle h = SI_HANDLE_NULL;
    if (ctx && ctx->physics.raycast) {
        ctx->physics.raycast(ctx, ctx->physics.user_data,
                             argv[0].as.v3, argv[1].as.v3, arg_f(&argv[2]), &h, NULL);
    }
    return si_val_entity(h);
}

static SiValue nat_physics_raycast_point(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiVec3 pt = { 0.0f, 0.0f, 0.0f };
    if (ctx && ctx->physics.raycast) {
        ctx->physics.raycast(ctx, ctx->physics.user_data,
                             argv[0].as.v3, argv[1].as.v3, arg_f(&argv[2]), NULL, &pt);
    }
    return si_val_vec3(pt.x, pt.y, pt.z);
}

static SiValue nat_physics_overlap_sphere(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    int count = 0;
    if (ctx && ctx->physics.overlap_sphere) {
        count = ctx->physics.overlap_sphere(ctx, ctx->physics.user_data,
                                            argv[0].as.v3, arg_f(&argv[1]));
    }
    return si_val_int(count);
}

/* ============================================================================
 * G. Input (input_*)
 * ============================================================================ */

static SiValue nat_input_key_down(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    int64_t k = arg_i(&argv[0]);
    if (!ctx || k < 0 || k >= SI_ENGINE_MAX_KEYS) return si_val_bool(false);
    return si_val_bool(ctx->keys_down[k]);
}

static SiValue nat_input_key_pressed(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    int64_t k = arg_i(&argv[0]);
    if (!ctx || k < 0 || k >= SI_ENGINE_MAX_KEYS) return si_val_bool(false);
    return si_val_bool(ctx->keys_pressed[k]);
}

static SiValue nat_input_key_released(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    int64_t k = arg_i(&argv[0]);
    if (!ctx || k < 0 || k >= SI_ENGINE_MAX_KEYS) return si_val_bool(false);
    return si_val_bool(ctx->keys_released[k]);
}

static SiValue nat_input_get_axis(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* axis = argv[0].as.s;
    if (!ctx || !axis) return si_val_float(0.0f);
    if (strcmp(axis, "Horizontal") == 0) return si_val_float(ctx->axis_horizontal);
    if (strcmp(axis, "Vertical") == 0)   return si_val_float(ctx->axis_vertical);
    return si_val_float(0.0f);
}

static SiValue nat_input_mouse_pos(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (!ctx) return si_val_vec2(0.0f, 0.0f);
    return si_val_vec2(ctx->mouse_pos.x, ctx->mouse_pos.y);
}

static SiValue nat_input_mouse_button(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    int64_t btn = arg_i(&argv[0]);
    if (!ctx || btn < 0 || btn >= SI_ENGINE_MAX_MOUSE_BTN) return si_val_bool(false);
    return si_val_bool(ctx->mouse_buttons[btn]);
}

/* ============================================================================
 * H. Camera & Projection (camera_*)
 * ============================================================================ */

static SiValue nat_camera_set_pos(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->cam_pos = argv[0].as.v3;
    return si_val_void();
}

static SiValue nat_camera_set_target(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->cam_target = argv[0].as.v3;
    return si_val_void();
}

static SiValue nat_camera_set_fov(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) {
        float fov = arg_f(&argv[0]);
        if (fov < 10.0f) fov = 10.0f;
        if (fov > 170.0f) fov = 170.0f;
        ctx->cam_fov = fov;
    }
    return si_val_void();
}

static SiValue nat_camera_screen_to_world_ray(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (!ctx) return si_val_vec3(0.0f, 0.0f, 1.0f);

    SiVec2 sp = argv[0].as.v2;
    float ndc_x = (2.0f * sp.x / ctx->screen_width) - 1.0f;
    float ndc_y = 1.0f - (2.0f * sp.y / ctx->screen_height);
    float aspect = ctx->screen_width / (ctx->screen_height > 0.0f ? ctx->screen_height : 1.0f);
    float tan_half = tanf(ctx->cam_fov * 0.5f * DEG2RAD);

    SiVec3 forward = v3_norm(v3_sub(ctx->cam_target, ctx->cam_pos));
    SiVec3 right = v3_norm(v3_cross((SiVec3){ 0.0f, 1.0f, 0.0f }, forward));
    SiVec3 up = v3_cross(forward, right);

    SiVec3 ray = {
        forward.x + right.x * (ndc_x * aspect * tan_half) + up.x * (ndc_y * tan_half),
        forward.y + right.y * (ndc_x * aspect * tan_half) + up.y * (ndc_y * tan_half),
        forward.z + right.z * (ndc_x * aspect * tan_half) + up.z * (ndc_y * tan_half)
    };
    ray = v3_norm(ray);
    return si_val_vec3(ray.x, ray.y, ray.z);
}

static SiValue nat_camera_world_to_screen(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (!ctx) return si_val_vec2(0.0f, 0.0f);

    SiVec3 rel = v3_sub(argv[0].as.v3, ctx->cam_pos);
    SiVec3 forward = v3_norm(v3_sub(ctx->cam_target, ctx->cam_pos));
    SiVec3 right = v3_norm(v3_cross((SiVec3){ 0.0f, 1.0f, 0.0f }, forward));
    SiVec3 up = v3_cross(forward, right);

    float z = v3_dot(rel, forward);
    if (z <= 0.001f) return si_val_vec2(-1.0f, -1.0f);

    float x = v3_dot(rel, right);
    float y = v3_dot(rel, up);
    float aspect = ctx->screen_width / (ctx->screen_height > 0.0f ? ctx->screen_height : 1.0f);
    float tan_half = tanf(ctx->cam_fov * 0.5f * DEG2RAD);

    float ndc_x = x / (z * aspect * tan_half);
    float ndc_y = y / (z * tan_half);

    return si_val_vec2((ndc_x + 1.0f) * 0.5f * ctx->screen_width,
                       (1.0f - ndc_y) * 0.5f * ctx->screen_height);
}

/* ============================================================================
 * I. Audio (audio_*)
 * ============================================================================ */

static SiValue nat_audio_play_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* snd = argv[0].as.s ? argv[0].as.s : "";
    float vol = arg_f(&argv[1]);
    float pitch = arg_f(&argv[2]);
    if (ctx && ctx->gfx.audio_play_2d) {
        ctx->gfx.audio_play_2d(snd, vol, pitch);
    } else {
        printf("[AUDIO 2D] '%s' (vol=%.2f, pitch=%.2f)\n", snd, vol, pitch);
    }
    return si_val_void();
}

static SiValue nat_audio_play_3d(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* snd = argv[0].as.s ? argv[0].as.s : "";
    SiVec3 p = argv[1].as.v3;
    float vol = arg_f(&argv[2]);
    if (ctx && ctx->gfx.audio_play_3d) {
        ctx->gfx.audio_play_3d(snd, p, vol, ctx->cam_pos);
    } else {
        printf("[AUDIO 3D] '%s' pos=(%.2f, %.2f, %.2f) vol=%.2f\n", snd, p.x, p.y, p.z, vol);
    }
    return si_val_void();
}

static SiValue nat_audio_play_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* track = argv[0].as.s ? argv[0].as.s : "";
    float vol = arg_f(&argv[1]);
    bool loop = argv[2].as.b;
    if (ctx) {
        snprintf(ctx->current_music, sizeof(ctx->current_music), "%s", track);
        ctx->music_playing = true;
    }
    if (ctx && ctx->gfx.audio_play_music) {
        ctx->gfx.audio_play_music(track, vol, loop);
    } else {
        printf("[MUSIC] Play '%s' (vol=%.2f, loop=%s)\n", track, vol, loop ? "true" : "false");
    }
    return si_val_void();
}

static SiValue nat_audio_stop_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->music_playing = false;
    if (ctx && ctx->gfx.audio_stop_music) {
        ctx->gfx.audio_stop_music();
    } else {
        printf("[MUSIC] Stop\n");
    }
    return si_val_void();
}

/* ============================================================================
 * J. Scenes & Diagnostics (scene_* / debug_*)
 * ============================================================================ */

static SiValue nat_scene_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* name = argv[0].as.s ? argv[0].as.s : "";
    if (ctx) {
        snprintf(ctx->current_scene, sizeof(ctx->current_scene), "%s", name);
    }
    printf("[SCENE] Carregando cena '%s'\n", name);
    return si_val_void();
}

static SiValue nat_scene_get_current(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_str(ctx ? ctx->current_scene : "");
}

static SiValue nat_debug_log(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    printf("[LOG] %s\n", argv[0].as.s ? argv[0].as.s : "");
    return si_val_void();
}

static SiValue nat_debug_warn(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    printf("[WARN] %s\n", argv[0].as.s ? argv[0].as.s : "");
    return si_val_void();
}

static SiValue nat_debug_error(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    fprintf(stderr, "[ERROR] %s\n", argv[0].as.s ? argv[0].as.s : "");
    return si_val_void();
}

static SiValue nat_debug_draw_line(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiVec3 a = argv[0].as.v3, b = argv[1].as.v3;
    SiColor c = argv[2].as.c;
    float dur = arg_f(&argv[3]);

    if (ctx && ctx->debug_line_count < SI_ENGINE_MAX_DEBUG_LINES) {
        ctx->debug_lines[ctx->debug_line_count++] = (SiDebugLine){
            .start = a,
            .end = b,
            .color = c,
            .time_left = dur > 0.0f ? dur : 0.02f
        };
    }

    if (!ctx || ctx->headless_log) {
        printf("[DEBUG LINE] (%.2f,%.2f,%.2f) -> (%.2f,%.2f,%.2f) rgba=(%.2f,%.2f,%.2f,%.2f) dur=%.2fs\n",
               a.x, a.y, a.z, b.x, b.y, b.z, c.r, c.g, c.b, c.a, dur);
    }
    return si_val_void();
}

/* ============================================================================
 * M. Window, Extended Input, Resources, 2D & 3D (Dispatched via SiGfxBackend)
 * ============================================================================ */

static SiValue nat_window_set_size(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_set_size) ctx->gfx.window_set_size((int)arg_i(&argv[0]), (int)arg_i(&argv[1]));
    return si_val_void();
}

static SiValue nat_window_set_title(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_set_title) ctx->gfx.window_set_title(argv[0].as.s);
    return si_val_void();
}

static SiValue nat_input_mouse_wheel(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_float((ctx && ctx->gfx.input_mouse_wheel) ? ctx->gfx.input_mouse_wheel() : 0.0f);
}

static SiValue nat_input_gamepad_available(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_bool((ctx && ctx->gfx.input_gamepad_available) ? ctx->gfx.input_gamepad_available((int)arg_i(&argv[0])) : false);
}

static SiValue nat_input_gamepad_button_pressed(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_bool((ctx && ctx->gfx.input_gamepad_button_pressed) ? ctx->gfx.input_gamepad_button_pressed((int)arg_i(&argv[0]), (int)arg_i(&argv[1])) : false);
}

static SiValue nat_input_gamepad_axis(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_float((ctx && ctx->gfx.input_gamepad_axis) ? ctx->gfx.input_gamepad_axis((int)arg_i(&argv[0]), (int)arg_i(&argv[1])) : 0.0f);
}

static SiValue nat_image_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_int((ctx && ctx->gfx.image_load) ? (int64_t)ctx->gfx.image_load(argv[0].as.s) : 0);
}

static SiValue nat_image_unload(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.image_unload) ctx->gfx.image_unload((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_texture_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_int((ctx && ctx->gfx.texture_load) ? (int64_t)ctx->gfx.texture_load(argv[0].as.s) : 0);
}

static SiValue nat_texture_from_image(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_int((ctx && ctx->gfx.texture_from_image) ? (int64_t)ctx->gfx.texture_from_image((SiHandle)arg_i(&argv[0])) : 0);
}

static SiValue nat_texture_unload(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.texture_unload) ctx->gfx.texture_unload((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_draw_texture(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_texture) ctx->gfx.draw_texture((SiHandle)arg_i(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]), argv[3].as.c);
    return si_val_void();
}

static SiValue nat_draw_texture_ex(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_texture_ex) ctx->gfx.draw_texture_ex((SiHandle)arg_i(&argv[0]), argv[1].as.v2, arg_f(&argv[2]), arg_f(&argv[3]), argv[4].as.c);
    return si_val_void();
}

static SiValue nat_draw_rect(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_rect) ctx->gfx.draw_rect(arg_f(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]), arg_f(&argv[3]), argv[4].as.c);
    return si_val_void();
}

static SiValue nat_draw_circle(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_circle) ctx->gfx.draw_circle(arg_f(&argv[0]), arg_f(&argv[1]), arg_f(&argv[2]), argv[3].as.c);
    return si_val_void();
}

static SiValue nat_model_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_int((ctx && ctx->gfx.model_load) ? (int64_t)ctx->gfx.model_load(argv[0].as.s) : 0);
}

static SiValue nat_model_unload(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.model_unload) ctx->gfx.model_unload((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_model_draw(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.model_draw) ctx->gfx.model_draw((SiHandle)arg_i(&argv[0]), argv[1].as.v3, arg_f(&argv[2]), argv[3].as.c);
    return si_val_void();
}

static SiValue nat_model_draw_ex(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.model_draw_ex) ctx->gfx.model_draw_ex((SiHandle)arg_i(&argv[0]), argv[1].as.v3, argv[2].as.v3, arg_f(&argv[3]), argv[4].as.v3, argv[5].as.c);
    return si_val_void();
}

static SiValue nat_anim_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_int((ctx && ctx->gfx.anim_load) ? (int64_t)ctx->gfx.anim_load(argv[0].as.s) : 0);
}

static SiValue nat_anim_unload(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.anim_unload) ctx->gfx.anim_unload((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_anim_update(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.anim_update) ctx->gfx.anim_update((SiHandle)arg_i(&argv[0]), (SiHandle)arg_i(&argv[1]), (int)arg_i(&argv[2]), (int)arg_i(&argv[3]));
    return si_val_void();
}

static SiValue nat_anim_is_valid(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    return si_val_bool((ctx && ctx->gfx.anim_is_valid) ? ctx->gfx.anim_is_valid((SiHandle)arg_i(&argv[0]), (SiHandle)arg_i(&argv[1]), (int)arg_i(&argv[2])) : false);
}

static SiValue nat_shader_load(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* vp = argv[0].as.s ? argv[0].as.s : "";
    const char* fp = argv[1].as.s ? argv[1].as.s : "";
    return si_val_int((ctx && ctx->gfx.shader_load) ? (int64_t)ctx->gfx.shader_load(vp, fp) : 0);
}

static SiValue nat_shader_unload(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.shader_unload) ctx->gfx.shader_unload((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_shader_begin(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.shader_begin) ctx->gfx.shader_begin((SiHandle)arg_i(&argv[0]));
    return si_val_void();
}

static SiValue nat_shader_end(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.shader_end) ctx->gfx.shader_end();
    return si_val_void();
}

static SiValue nat_shader_set_float(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.shader_set_float) ctx->gfx.shader_set_float((SiHandle)arg_i(&argv[0]), argv[1].as.s ? argv[1].as.s : "", arg_f(&argv[2]));
    return si_val_void();
}

static SiValue nat_shader_set_vec3(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.shader_set_vec3) ctx->gfx.shader_set_vec3((SiHandle)arg_i(&argv[0]), argv[1].as.s ? argv[1].as.s : "", argv[2].as.v3);
    return si_val_void();
}

static SiValue nat_entity_find_with_tag(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* tag = argv[0].as.s ? argv[0].as.s : "";
    if (!ctx || !tag[0]) return si_val_entity(SI_HANDLE_NULL);
    for (int i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (e->occupied && e->active && strcmp(e->tag, tag) == 0) {
            return si_val_entity(((uint32_t)e->generation << 16) | (uint32_t)(i + 1));
        }
    }
    return si_val_entity(SI_HANDLE_NULL);
}

static SiValue nat_entity_count_with_tag(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* tag = argv[0].as.s ? argv[0].as.s : "";
    if (!ctx || !tag[0]) return si_val_int(0);
    int count = 0;
    for (int i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (e->occupied && e->active && strcmp(e->tag, tag) == 0) count++;
    }
    return si_val_int(count);
}

static SiValue nat_entity_add_component(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiEntitySlot* e = si_engine_get_entity(ctx, argv[0].as.handle);
    const char* cname = argv[1].as.s ? argv[1].as.s : "";
    if (!e || !cname[0]) return si_val_int(0);
    for (int i = 0; i < e->component_count; i++) {
        if (strcmp(e->components[i], cname) == 0) return si_val_int(i + 1);
    }
    if (e->component_count >= SI_ENTITY_MAX_COMPONENTS) return si_val_int(0);
    int idx = e->component_count++;
    snprintf(e->components[idx], sizeof(e->components[idx]), "%s", cname);
    return si_val_int(idx + 1);
}

static SiValue nat_entity_get_component(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiEntitySlot* e = si_engine_get_entity(ctx, argv[0].as.handle);
    const char* cname = argv[1].as.s ? argv[1].as.s : "";
    if (!e || !cname[0]) return si_val_int(0);
    for (int i = 0; i < e->component_count; i++) {
        if (strcmp(e->components[i], cname) == 0) return si_val_int(i + 1);
    }
    return si_val_int(0);
}

/* ============================================================================
 * N. 2D/3D Best-of-Breed (Pygame + Unity 6 + Godot 4 — Zero Malloc)
 * ============================================================================ */

static SiValue nat_window_clear(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_clear) ctx->gfx.window_clear(argv[0].as.c);
    return si_val_void();
}

static SiValue nat_window_get_width(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_get_width) return si_val_int(ctx->gfx.window_get_width());
    return si_val_int(ctx ? (int64_t)ctx->screen_width : 1280);
}

static SiValue nat_window_get_height(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_get_height) return si_val_int(ctx->gfx.window_get_height());
    return si_val_int(ctx ? (int64_t)ctx->screen_height : 720);
}

static SiValue nat_window_get_full(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.window_get_full) ctx->gfx.window_get_full();
    return si_val_void();
}

static SiValue nat_scene_set_mode_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.scene_set_mode_2d) ctx->gfx.scene_set_mode_2d(argv[0].as.b);
    return si_val_void();
}

static SiValue nat_camera2d_set(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.camera2d_set) ctx->gfx.camera2d_set(argv[0].as.v2, arg_f(&argv[1]));
    return si_val_void();
}

static SiValue nat_texture_set_filter(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.texture_set_filter) ctx->gfx.texture_set_filter((SiHandle)arg_i(&argv[0]), argv[1].as.b);
    return si_val_void();
}

static SiValue nat_texture_get_size(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.texture_get_size) {
        SiVec2 s = ctx->gfx.texture_get_size((SiHandle)arg_i(&argv[0]));
        return si_val_vec2(s.x, s.y);
    }
    return si_val_vec2(0.0f, 0.0f);
}

static SiValue nat_draw_texture_rec(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_texture_rec) {
        SiVec2 sp = argv[1].as.v2, ss = argv[2].as.v2, dp = argv[3].as.v2;
        ctx->gfx.draw_texture_rec((SiHandle)arg_i(&argv[0]), sp.x, sp.y, ss.x, ss.y, dp, argv[4].as.c);
    }
    return si_val_void();
}

static SiValue nat_draw_texture_pro(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_texture_pro) {
        ctx->gfx.draw_texture_pro((SiHandle)arg_i(&argv[0]),
                                  argv[1].as.v2, argv[2].as.v2,
                                  argv[3].as.v2, argv[4].as.v2,
                                  argv[5].as.c);
    }
    return si_val_void();
}

static SiValue nat_draw_line_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_line_2d) {
        ctx->gfx.draw_line_2d(argv[0].as.v2, argv[1].as.v2, arg_f(&argv[2]), argv[3].as.c);
    }
    return si_val_void();
}

static SiValue nat_draw_text(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.draw_text_2d) {
        ctx->gfx.draw_text_2d(argv[0].as.s ? argv[0].as.s : "",
                              arg_f(&argv[1]), arg_f(&argv[2]),
                              (int)arg_i(&argv[3]), argv[4].as.c);
    }
    return si_val_void();
}

static SiValue nat_collide_rect_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec2 pa = argv[0].as.v2, sa = argv[1].as.v2;
    SiVec2 pb = argv[2].as.v2, sb = argv[3].as.v2;
    bool hit = (pa.x < pb.x + sb.x) && (pa.x + sa.x > pb.x) &&
               (pa.y < pb.y + sb.y) && (pa.y + sa.y > pb.y);
    return si_val_bool(hit);
}

static SiValue nat_collide_point_rect_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec2 pt = argv[0].as.v2, rp = argv[1].as.v2, rs = argv[2].as.v2;
    bool hit = (pt.x >= rp.x) && (pt.x <= rp.x + rs.x) &&
               (pt.y >= rp.y) && (pt.y <= rp.y + rs.y);
    return si_val_bool(hit);
}

static SiValue nat_collide_circle_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec2 ca = argv[0].as.v2, cb = argv[2].as.v2;
    float ra = arg_f(&argv[1]), rb = arg_f(&argv[3]);
    float dx = ca.x - cb.x, dy = ca.y - cb.y;
    float rsum = ra + rb;
    return si_val_bool((dx * dx + dy * dy) <= (rsum * rsum));
}

static SiValue nat_light_set_dir(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.light_set_dir) {
        ctx->gfx.light_set_dir(argv[0].as.v3, argv[1].as.c, arg_f(&argv[2]));
    }
    return si_val_void();
}

static SiValue nat_light_set_ambient(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.light_set_ambient) ctx->gfx.light_set_ambient(argv[0].as.c);
    return si_val_void();
}

static SiValue nat_physics_check_sphere(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (!ctx || !ctx->physics.overlap_sphere) return si_val_bool(false);
    int count = ctx->physics.overlap_sphere(ctx->physics.user_data, ctx, argv[0].as.v3, arg_f(&argv[1]));
    return si_val_bool(count > 0);
}

static SiValue nat_physics_move_and_slide(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    SiEntitySlot* e = si_engine_get_entity(ctx, argv[0].as.handle);
    if (!e || !ctx) return si_val_bool(false);

    float dt = ctx->delta_time > 0.0f ? ctx->delta_time : 0.016f;
    SiVec3 vel = argv[1].as.v3;
    e->pos.x += vel.x * dt;
    e->pos.y += vel.y * dt;
    e->pos.z += vel.z * dt;

    bool collided = false;
    float r_self = e->radius > 0.0f ? e->radius : 0.5f;
    for (int i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* o = &ctx->entities[i];
        if (!o->occupied || !o->active || o == e) continue;
        float dx = e->pos.x - o->pos.x;
        float dy = e->pos.y - o->pos.y;
        float dz = e->pos.z - o->pos.z;
        float dist_sq = dx * dx + dy * dy + dz * dz;
        float min_d = r_self + (o->radius > 0.0f ? o->radius : 0.5f);
        if (dist_sq < min_d * min_d) {
            collided = true;
            float dist = sqrtf(dist_sq);
            if (dist > 1e-5f) {
                float push = min_d - dist;
                e->pos.x += (dx / dist) * push;
                e->pos.y += (dy / dist) * push;
                e->pos.z += (dz / dist) * push;
            } else {
                e->pos.x += min_d;
            }
        }
    }
    return si_val_bool(collided);
}

static SiValue nat_audio_pause_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->music_playing = false;
    if (ctx && ctx->gfx.audio_pause_music) ctx->gfx.audio_pause_music();
    return si_val_void();
}

static SiValue nat_audio_resume_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->music_playing = true;
    if (ctx && ctx->gfx.audio_resume_music) ctx->gfx.audio_resume_music();
    return si_val_void();
}

static SiValue nat_audio_set_music_volume(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.audio_set_music_volume) ctx->gfx.audio_set_music_volume(arg_f(&argv[0]));
    return si_val_void();
}

static SiValue nat_audio_is_music_playing(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx && ctx->gfx.audio_is_music_playing) return si_val_bool(ctx->gfx.audio_is_music_playing());
    return si_val_bool(ctx ? ctx->music_playing : false);
}

/* ============================================================================
 * Bulk Registration in the VM (via si_register_native)
 * ============================================================================ */

bool si_stdlib_register_all(SiVM* vm) {
    if (!vm) return false;
    bool ok = true;

    /* A. Math & Structural Types */
    ok &= si_register_native(vm, "vec2",                  nat_vec2);
    ok &= si_register_native(vm, "vec2_add",              nat_vec2_add);
    ok &= si_register_native(vm, "vec2_sub",              nat_vec2_sub);
    ok &= si_register_native(vm, "vec2_scale",            nat_vec2_scale);
    ok &= si_register_native(vm, "vec2_length",           nat_vec2_length);
    ok &= si_register_native(vm, "vec2_normalize",        nat_vec2_normalize);
    ok &= si_register_native(vm, "vec2_distance",         nat_vec2_distance);
    ok &= si_register_native(vm, "vec2_dot",              nat_vec2_dot);

    ok &= si_register_native(vm, "vec3",                  nat_vec3);
    ok &= si_register_native(vm, "vec3_add",              nat_vec3_add);
    ok &= si_register_native(vm, "vec3_sub",              nat_vec3_sub);
    ok &= si_register_native(vm, "vec3_scale",            nat_vec3_scale);
    ok &= si_register_native(vm, "vec3_length",           nat_vec3_length);
    ok &= si_register_native(vm, "vec3_normalize",        nat_vec3_normalize);
    ok &= si_register_native(vm, "vec3_distance",         nat_vec3_distance);
    ok &= si_register_native(vm, "vec3_dot",              nat_vec3_dot);
    ok &= si_register_native(vm, "vec3_cross",            nat_vec3_cross);
    ok &= si_register_native(vm, "vec3_lerp",             nat_vec3_lerp);

    ok &= si_register_native(vm, "quat",                  nat_quat);
    ok &= si_register_native(vm, "quat_euler",            nat_quat_euler);
    ok &= si_register_native(vm, "quat_to_euler",         nat_quat_to_euler);
    ok &= si_register_native(vm, "quat_slerp",            nat_quat_slerp);
    ok &= si_register_native(vm, "quat_look_rotation",    nat_quat_look_rotation);

    ok &= si_register_native(vm, "color",                 nat_color);
    ok &= si_register_native(vm, "color_lerp",            nat_color_lerp);

    /* B. Math Utilities */
    ok &= si_register_native(vm, "math_clamp",            nat_math_clamp);
    ok &= si_register_native(vm, "math_lerp",             nat_math_lerp);
    ok &= si_register_native(vm, "math_sin",              nat_math_sin);
    ok &= si_register_native(vm, "math_cos",              nat_math_cos);
    ok &= si_register_native(vm, "math_atan2",            nat_math_atan2);
    ok &= si_register_native(vm, "math_abs",              nat_math_abs);
    ok &= si_register_native(vm, "math_sqrt",             nat_math_sqrt);
    ok &= si_register_native(vm, "math_min",              nat_math_min);
    ok &= si_register_native(vm, "math_max",              nat_math_max);
    ok &= si_register_native(vm, "math_random_range",     nat_math_random_range);
    ok &= si_register_native(vm, "math_random_seed",      nat_math_random_seed);
    ok &= si_register_native(vm, "math_perlin",           nat_math_perlin);

    /* C. Time */
    ok &= si_register_native(vm, "time_delta",            nat_time_delta);
    ok &= si_register_native(vm, "time_elapsed",          nat_time_elapsed);
    ok &= si_register_native(vm, "time_scale",            nat_time_scale);

    /* D. Entities & Lifecycle */
    ok &= si_register_native(vm, "entity_spawn",          nat_entity_spawn);
    ok &= si_register_native(vm, "entity_destroy",        nat_entity_destroy);
    ok &= si_register_native(vm, "entity_find",           nat_entity_find);
    ok &= si_register_native(vm, "entity_is_valid",       nat_entity_is_valid);
    ok &= si_register_native(vm, "entity_set_active",     nat_entity_set_active);
    ok &= si_register_native(vm, "entity_set_color",      nat_entity_set_color);
    ok &= si_register_native(vm, "entity_get_tag",        nat_entity_get_tag);
    ok &= si_register_native(vm, "entity_has_tag",        nat_entity_has_tag);

    /* E. Spatial Transform & Hierarchy */
    ok &= si_register_native(vm, "transform_get_pos",     nat_transform_get_pos);
    ok &= si_register_native(vm, "transform_set_pos",     nat_transform_set_pos);
    ok &= si_register_native(vm, "transform_get_rot",     nat_transform_get_rot);
    ok &= si_register_native(vm, "transform_set_rot",     nat_transform_set_rot);
    ok &= si_register_native(vm, "transform_get_scale",   nat_transform_get_scale);
    ok &= si_register_native(vm, "transform_set_scale",   nat_transform_set_scale);
    ok &= si_register_native(vm, "transform_translate",   nat_transform_translate);
    ok &= si_register_native(vm, "transform_rotate",      nat_transform_rotate);
    ok &= si_register_native(vm, "transform_look_at",     nat_transform_look_at);
    ok &= si_register_native(vm, "transform_get_forward", nat_transform_get_forward);
    ok &= si_register_native(vm, "transform_get_right",   nat_transform_get_right);
    ok &= si_register_native(vm, "transform_set_parent",  nat_transform_set_parent);

    /* F. Physics, Collision & Raycasting */
    ok &= si_register_native(vm, "physics_add_force",       nat_physics_add_force);
    ok &= si_register_native(vm, "physics_set_velocity",    nat_physics_set_velocity);
    ok &= si_register_native(vm, "physics_get_velocity",    nat_physics_get_velocity);
    ok &= si_register_native(vm, "physics_raycast",         nat_physics_raycast);
    ok &= si_register_native(vm, "physics_raycast_entity",  nat_physics_raycast_entity);
    ok &= si_register_native(vm, "physics_raycast_point",   nat_physics_raycast_point);
    ok &= si_register_native(vm, "physics_overlap_sphere",  nat_physics_overlap_sphere);

    /* G. Input */
    ok &= si_register_native(vm, "input_key_down",        nat_input_key_down);
    ok &= si_register_native(vm, "input_key_pressed",     nat_input_key_pressed);
    ok &= si_register_native(vm, "input_key_released",    nat_input_key_released);
    ok &= si_register_native(vm, "input_get_axis",        nat_input_get_axis);
    ok &= si_register_native(vm, "input_mouse_pos",       nat_input_mouse_pos);
    ok &= si_register_native(vm, "input_mouse_button",    nat_input_mouse_button);

    /* H. Camera & Projection */
    ok &= si_register_native(vm, "camera_set_pos",              nat_camera_set_pos);
    ok &= si_register_native(vm, "camera_set_target",           nat_camera_set_target);
    ok &= si_register_native(vm, "camera_set_fov",              nat_camera_set_fov);
    ok &= si_register_native(vm, "camera_screen_to_world_ray",  nat_camera_screen_to_world_ray);
    ok &= si_register_native(vm, "camera_world_to_screen",      nat_camera_world_to_screen);

    /* I. Audio */
    ok &= si_register_native(vm, "audio_play_2d",         nat_audio_play_2d);
    ok &= si_register_native(vm, "audio_play_3d",         nat_audio_play_3d);
    ok &= si_register_native(vm, "audio_play_music",      nat_audio_play_music);
    ok &= si_register_native(vm, "audio_stop_music",      nat_audio_stop_music);

    /* J. Scenes & Diagnostics */
    ok &= si_register_native(vm, "scene_load",            nat_scene_load);
    ok &= si_register_native(vm, "scene_get_current",     nat_scene_get_current);
    ok &= si_register_native(vm, "debug_log",             nat_debug_log);
    ok &= si_register_native(vm, "debug_warn",            nat_debug_warn);
    ok &= si_register_native(vm, "debug_error",           nat_debug_error);
    ok &= si_register_native(vm, "debug_draw_line",       nat_debug_draw_line);

    /* M. Window, Extended Input, Resources, 2D & 3D */
    ok &= si_register_native(vm, "window_set_size",              nat_window_set_size);
    ok &= si_register_native(vm, "window_set_title",             nat_window_set_title);
    ok &= si_register_native(vm, "input_mouse_wheel",            nat_input_mouse_wheel);
    ok &= si_register_native(vm, "input_gamepad_available",      nat_input_gamepad_available);
    ok &= si_register_native(vm, "input_gamepad_button_pressed", nat_input_gamepad_button_pressed);
    ok &= si_register_native(vm, "input_gamepad_axis",           nat_input_gamepad_axis);
    ok &= si_register_native(vm, "image_load",                   nat_image_load);
    ok &= si_register_native(vm, "image_unload",                 nat_image_unload);
    ok &= si_register_native(vm, "texture_load",                 nat_texture_load);
    ok &= si_register_native(vm, "texture_from_image",           nat_texture_from_image);
    ok &= si_register_native(vm, "texture_unload",               nat_texture_unload);
    ok &= si_register_native(vm, "draw_texture",                 nat_draw_texture);
    ok &= si_register_native(vm, "draw_texture_ex",              nat_draw_texture_ex);
    ok &= si_register_native(vm, "draw_rect",                    nat_draw_rect);
    ok &= si_register_native(vm, "draw_circle",                  nat_draw_circle);
    ok &= si_register_native(vm, "model_load",                   nat_model_load);
    ok &= si_register_native(vm, "model_unload",                 nat_model_unload);
    ok &= si_register_native(vm, "model_draw",                   nat_model_draw);
    ok &= si_register_native(vm, "model_draw_ex",                nat_model_draw_ex);
    ok &= si_register_native(vm, "anim_load",                    nat_anim_load);
    ok &= si_register_native(vm, "anim_unload",                  nat_anim_unload);
    ok &= si_register_native(vm, "anim_update",                  nat_anim_update);
    ok &= si_register_native(vm, "anim_is_valid",                nat_anim_is_valid);
    ok &= si_register_native(vm, "shader_load",                  nat_shader_load);
    ok &= si_register_native(vm, "shader_unload",                nat_shader_unload);
    ok &= si_register_native(vm, "shader_begin",                 nat_shader_begin);
    ok &= si_register_native(vm, "shader_end",                   nat_shader_end);
    ok &= si_register_native(vm, "shader_set_float",             nat_shader_set_float);
    ok &= si_register_native(vm, "shader_set_vec3",              nat_shader_set_vec3);
    ok &= si_register_native(vm, "entity_find_with_tag",         nat_entity_find_with_tag);
    ok &= si_register_native(vm, "entity_count_with_tag",        nat_entity_count_with_tag);
    ok &= si_register_native(vm, "entity_add_component",         nat_entity_add_component);
    ok &= si_register_native(vm, "entity_get_component",         nat_entity_get_component);

    /* N. 2D/3D Best-of-Breed */
    ok &= si_register_native(vm, "window_clear",                 nat_window_clear);
    ok &= si_register_native(vm, "window_get_width",             nat_window_get_width);
    ok &= si_register_native(vm, "window_get_height",            nat_window_get_height);
    ok &= si_register_native(vm, "window_get_full",              nat_window_get_full);
    ok &= si_register_native(vm, "scene_set_mode_2d",            nat_scene_set_mode_2d);
    ok &= si_register_native(vm, "camera2d_set",                 nat_camera2d_set);
    ok &= si_register_native(vm, "texture_set_filter",           nat_texture_set_filter);
    ok &= si_register_native(vm, "texture_get_size",             nat_texture_get_size);
    ok &= si_register_native(vm, "draw_texture_rec",             nat_draw_texture_rec);
    ok &= si_register_native(vm, "draw_texture_pro",             nat_draw_texture_pro);
    ok &= si_register_native(vm, "draw_line_2d",                 nat_draw_line_2d);
    ok &= si_register_native(vm, "draw_text",                    nat_draw_text);
    ok &= si_register_native(vm, "collide_rect_2d",              nat_collide_rect_2d);
    ok &= si_register_native(vm, "collide_point_rect_2d",        nat_collide_point_rect_2d);
    ok &= si_register_native(vm, "collide_circle_2d",            nat_collide_circle_2d);
    ok &= si_register_native(vm, "light_set_dir",                nat_light_set_dir);
    ok &= si_register_native(vm, "light_set_ambient",            nat_light_set_ambient);
    ok &= si_register_native(vm, "physics_check_sphere",         nat_physics_check_sphere);
    ok &= si_register_native(vm, "physics_move_and_slide",       nat_physics_move_and_slide);
    ok &= si_register_native(vm, "audio_pause_music",            nat_audio_pause_music);
    ok &= si_register_native(vm, "audio_resume_music",           nat_audio_resume_music);
    ok &= si_register_native(vm, "audio_set_music_volume",       nat_audio_set_music_volume);
    ok &= si_register_native(vm, "audio_is_music_playing",       nat_audio_is_music_playing);

    return ok;
}
