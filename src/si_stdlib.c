#include "si_stdlib.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD ((float)(M_PI / 180.0))
#define RAD2DEG ((float)(180.0 / M_PI))

/* ============================================================================
 * Tabela de Assinaturas Estáticas da Biblioteca Padrão (.si Runtime API)
 * Usada pelo compilador para validação estática de tipos e aridade.
 * ============================================================================ */

static const SiNativeSig k_stdlib_sigs[] = {
    /* Core */
    { "print",                    SI_TYPE_VOID,   -1, { SI_TYPE_VOID } },
    { "wait",                     SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },

    /* A. Tipos Matemáticos e Estruturais */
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

    /* B. Matemática Utilitária */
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

    /* C. Tempo */
    { "time_delta",               SI_TYPE_FLOAT,   0, { SI_TYPE_VOID } },
    { "time_elapsed",             SI_TYPE_FLOAT,   0, { SI_TYPE_VOID } },
    { "time_scale",               SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },

    /* D. Entidades e Ciclo de Vida */
    { "entity_spawn",             SI_TYPE_ENTITY,  3, { SI_TYPE_STR, SI_TYPE_VEC3, SI_TYPE_QUAT } },
    { "entity_destroy",           SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_FLOAT } },
    { "entity_find",              SI_TYPE_ENTITY,  1, { SI_TYPE_STR } },
    { "entity_is_valid",          SI_TYPE_BOOL,    1, { SI_TYPE_ENTITY } },
    { "entity_set_active",        SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_BOOL } },
    { "entity_set_color",         SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_COLOR } },
    { "entity_get_tag",           SI_TYPE_STR,     1, { SI_TYPE_ENTITY } },
    { "entity_has_tag",           SI_TYPE_BOOL,    2, { SI_TYPE_ENTITY, SI_TYPE_STR } },

    /* E. Transformação Espacial e Hierarquia */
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

    /* F. Física, Colisão e Raycasting */
    { "physics_add_force",        SI_TYPE_VOID,    3, { SI_TYPE_ENTITY, SI_TYPE_VEC3, SI_TYPE_INT } },
    { "physics_set_velocity",     SI_TYPE_VOID,    2, { SI_TYPE_ENTITY, SI_TYPE_VEC3 } },
    { "physics_get_velocity",     SI_TYPE_VEC3,    1, { SI_TYPE_ENTITY } },
    { "physics_raycast",          SI_TYPE_BOOL,    3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_raycast_entity",   SI_TYPE_ENTITY,  3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_raycast_point",    SI_TYPE_VEC3,    3, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "physics_overlap_sphere",   SI_TYPE_INT,     2, { SI_TYPE_VEC3, SI_TYPE_FLOAT } },

    /* G. Entrada de Controles */
    { "input_key_down",           SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_key_pressed",        SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_key_released",       SI_TYPE_BOOL,    1, { SI_TYPE_INT } },
    { "input_get_axis",           SI_TYPE_FLOAT,   1, { SI_TYPE_STR } },
    { "input_mouse_pos",          SI_TYPE_VEC2,    0, { SI_TYPE_VOID } },
    { "input_mouse_button",       SI_TYPE_BOOL,    1, { SI_TYPE_INT } },

    /* H. Câmera e Projeção */
    { "camera_set_pos",           SI_TYPE_VOID,    1, { SI_TYPE_VEC3 } },
    { "camera_set_target",        SI_TYPE_VOID,    1, { SI_TYPE_VEC3 } },
    { "camera_set_fov",           SI_TYPE_VOID,    1, { SI_TYPE_FLOAT } },
    { "camera_screen_to_world_ray", SI_TYPE_VEC3,  1, { SI_TYPE_VEC2 } },
    { "camera_world_to_screen",   SI_TYPE_VEC2,    1, { SI_TYPE_VEC3 } },

    /* I. Áudio */
    { "audio_play_2d",            SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_FLOAT, SI_TYPE_FLOAT } },
    { "audio_play_3d",            SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_VEC3, SI_TYPE_FLOAT } },
    { "audio_play_music",         SI_TYPE_VOID,    3, { SI_TYPE_STR, SI_TYPE_FLOAT, SI_TYPE_BOOL } },
    { "audio_stop_music",         SI_TYPE_VOID,    0, { SI_TYPE_VOID } },

    /* J. Gerenciamento de Cenas e Diagnóstico */
    { "scene_load",               SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "scene_get_current",        SI_TYPE_STR,     0, { SI_TYPE_VOID } },
    { "debug_log",                SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_warn",               SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_error",              SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "debug_draw_line",          SI_TYPE_VOID,    4, { SI_TYPE_VEC3, SI_TYPE_VEC3, SI_TYPE_COLOR, SI_TYPE_FLOAT } },

    /* K. Controle de Scripts Cooperativos (SiScheduler) */
    { "script_run",               SI_TYPE_INT,     1, { SI_TYPE_STR } },
    { "script_stop",              SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "script_count",             SI_TYPE_INT,     0, { SI_TYPE_VOID } },

    /* L. Barramento de Eventos (SiEventBus) */
    { "event_on",                 SI_TYPE_BOOL,    2, { SI_TYPE_STR, SI_TYPE_STR } },
    { "event_off",                SI_TYPE_VOID,    1, { SI_TYPE_STR } },
    { "event_emit",               SI_TYPE_VOID,   -1, { SI_TYPE_STR } }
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
 * Helpers Internos (Matemática, Handles e Acesso ao Contexto)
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

/* Matemática de Vetores e Quatérnios */
static SiVec3 v3_sub(SiVec3 a, SiVec3 b) {
    SiVec3 r = { a.x - b.x, a.y - b.y, a.z - b.z };
    return r;
}

static float v3_dot(SiVec3 a, SiVec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static SiVec3 v3_cross(SiVec3 a, SiVec3 b) {
    SiVec3 r = {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
    return r;
}

static float v3_len(SiVec3 v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static SiVec3 v3_norm(SiVec3 v) {
    float len = v3_len(v);
    if (len < 1e-6f) {
        SiVec3 z = { 0.0f, 0.0f, 0.0f };
        return z;
    }
    SiVec3 r = { v.x / len, v.y / len, v.z / len };
    return r;
}

static SiQuat q_norm(SiQuat q) {
    float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len < 1e-6f) {
        SiQuat id = { 0.0f, 0.0f, 0.0f, 1.0f };
        return id;
    }
    SiQuat r = { q.x / len, q.y / len, q.z / len, q.w / len };
    return r;
}

static SiQuat q_mul(SiQuat a, SiQuat b) {
    SiQuat r = {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
    return r;
}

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

static SiVec3 q_rotate_vec3(SiQuat q, SiVec3 v) {
    SiVec3 u = { q.x, q.y, q.z };
    float s = q.w;
    SiVec3 t = v3_cross(u, v);
    t.x *= 2.0f; t.y *= 2.0f; t.z *= 2.0f;
    SiVec3 c = v3_cross(u, t);
    SiVec3 res = {
        v.x + s * t.x + c.x,
        v.y + s * t.y + c.y,
        v.z + s * t.z + c.z
    };
    return res;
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

    /* Converte matriz ortonormal [r, u, f] em quatérnio */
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
 * Ciclo de Vida do SiEngineContext (Zero malloc)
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

    /* Avança a simulação no backend de física ativo (padrão, JoltC, ODE ou Box2D) */
    if (ctx->physics.step) {
        ctx->physics.step(ctx, ctx->physics.user_data, dt);
    }

    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied) continue;

        /* Destruição agendada com delay */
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

    /* Atualiza timers das linhas de debug visual 3D */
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
 * A. Tipos Matemáticos e Estruturais (vec2, vec3, quat, color)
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
    return si_val_vec3(argv[0].as.v3.x + argv[1].as.v3.x,
                       argv[0].as.v3.y + argv[1].as.v3.y,
                       argv[0].as.v3.z + argv[1].as.v3.z);
}

static SiValue nat_vec3_sub(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = v3_sub(argv[0].as.v3, argv[1].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_scale(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    float s = arg_f(&argv[1]);
    return si_val_vec3(argv[0].as.v3.x * s,
                       argv[0].as.v3.y * s,
                       argv[0].as.v3.z * s);
}

static SiValue nat_vec3_length(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(v3_len(argv[0].as.v3));
}

static SiValue nat_vec3_normalize(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = v3_norm(argv[0].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_distance(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(v3_len(v3_sub(argv[0].as.v3, argv[1].as.v3)));
}

static SiValue nat_vec3_dot(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_float(v3_dot(argv[0].as.v3, argv[1].as.v3));
}

static SiValue nat_vec3_cross(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 r = v3_cross(argv[0].as.v3, argv[1].as.v3);
    return si_val_vec3(r.x, r.y, r.z);
}

static SiValue nat_vec3_lerp(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 a = argv[0].as.v3, b = argv[1].as.v3;
    float t = arg_f(&argv[2]);
    return si_val_vec3(a.x + (b.x - a.x) * t,
                       a.y + (b.y - a.y) * t,
                       a.z + (b.z - a.z) * t);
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
    SiColor a = argv[0].as.c, b = argv[1].as.c;
    float t = arg_f(&argv[2]);
    return si_val_color(a.r + (b.r - a.r) * t,
                        a.g + (b.g - a.g) * t,
                        a.b + (b.b - a.b) * t,
                        a.a + (b.a - a.a) * t);
}

/* ============================================================================
 * B. Matemática Utilitária (math_*)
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
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    uint32_t x = ctx ? ctx->rng_state : 0x12345678U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    if (ctx) ctx->rng_state = x;

    float norm = (float)(x & 0x00FFFFFFU) / (float)0x01000000U;
    float mn = arg_f(&argv[0]), mx = arg_f(&argv[1]);
    return si_val_float(mn + (mx - mn) * norm);
}

/* ============================================================================
 * C. Tempo (time_*)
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
 * D. Entidades e Ciclo de Vida (entity_*)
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
 * E. Transformação Espacial e Hierarquia (transform_*)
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
 * F. Física, Colisão e Raycasting (Despacho via SiPhysicsBackend plugável)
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
 * G. Entrada de Controles (input_*)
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
 * H. Câmera e Projeção (camera_*)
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
 * I. Áudio (audio_*)
 * ============================================================================ */

static SiValue nat_audio_play_2d(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    printf("[AUDIO 2D] '%s' (vol=%.2f, pitch=%.2f)\n",
           argv[0].as.s ? argv[0].as.s : "", arg_f(&argv[1]), arg_f(&argv[2]));
    return si_val_void();
}

static SiValue nat_audio_play_3d(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    SiVec3 p = argv[1].as.v3;
    printf("[AUDIO 3D] '%s' pos=(%.2f, %.2f, %.2f) vol=%.2f\n",
           argv[0].as.s ? argv[0].as.s : "", p.x, p.y, p.z, arg_f(&argv[2]));
    return si_val_void();
}

static SiValue nat_audio_play_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc;
    SiEngineContext* ctx = get_ctx(vm);
    const char* track = argv[0].as.s ? argv[0].as.s : "";
    if (ctx) {
        snprintf(ctx->current_music, sizeof(ctx->current_music), "%s", track);
        ctx->music_playing = true;
    }
    printf("[MUSIC] Play '%s' (vol=%.2f, loop=%s)\n",
           track, arg_f(&argv[1]), argv[2].as.b ? "true" : "false");
    return si_val_void();
}

static SiValue nat_audio_stop_music(SiVM* vm, int argc, SiValue* argv) {
    (void)argc; (void)argv;
    SiEngineContext* ctx = get_ctx(vm);
    if (ctx) ctx->music_playing = false;
    printf("[MUSIC] Stop\n");
    return si_val_void();
}

/* ============================================================================
 * J. Gerenciamento de Cenas e Diagnóstico (scene_* / debug_*)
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
 * Registro em Massa na VM (via si_register_native)
 * ============================================================================ */

bool si_stdlib_register_all(SiVM* vm) {
    if (!vm) return false;
    bool ok = true;

    /* A. Tipos Matemáticos e Estruturais */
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

    /* B. Matemática Utilitária */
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

    /* C. Tempo */
    ok &= si_register_native(vm, "time_delta",            nat_time_delta);
    ok &= si_register_native(vm, "time_elapsed",          nat_time_elapsed);
    ok &= si_register_native(vm, "time_scale",            nat_time_scale);

    /* D. Entidades e Ciclo de Vida */
    ok &= si_register_native(vm, "entity_spawn",          nat_entity_spawn);
    ok &= si_register_native(vm, "entity_destroy",        nat_entity_destroy);
    ok &= si_register_native(vm, "entity_find",           nat_entity_find);
    ok &= si_register_native(vm, "entity_is_valid",       nat_entity_is_valid);
    ok &= si_register_native(vm, "entity_set_active",     nat_entity_set_active);
    ok &= si_register_native(vm, "entity_set_color",      nat_entity_set_color);
    ok &= si_register_native(vm, "entity_get_tag",        nat_entity_get_tag);
    ok &= si_register_native(vm, "entity_has_tag",        nat_entity_has_tag);

    /* E. Transformação Espacial e Hierarquia */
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

    /* F. Física, Colisão e Raycasting */
    ok &= si_register_native(vm, "physics_add_force",       nat_physics_add_force);
    ok &= si_register_native(vm, "physics_set_velocity",    nat_physics_set_velocity);
    ok &= si_register_native(vm, "physics_get_velocity",    nat_physics_get_velocity);
    ok &= si_register_native(vm, "physics_raycast",         nat_physics_raycast);
    ok &= si_register_native(vm, "physics_raycast_entity",  nat_physics_raycast_entity);
    ok &= si_register_native(vm, "physics_raycast_point",   nat_physics_raycast_point);
    ok &= si_register_native(vm, "physics_overlap_sphere",  nat_physics_overlap_sphere);

    /* G. Entrada de Controles */
    ok &= si_register_native(vm, "input_key_down",        nat_input_key_down);
    ok &= si_register_native(vm, "input_key_pressed",     nat_input_key_pressed);
    ok &= si_register_native(vm, "input_key_released",    nat_input_key_released);
    ok &= si_register_native(vm, "input_get_axis",        nat_input_get_axis);
    ok &= si_register_native(vm, "input_mouse_pos",       nat_input_mouse_pos);
    ok &= si_register_native(vm, "input_mouse_button",    nat_input_mouse_button);

    /* H. Câmera e Projeção */
    ok &= si_register_native(vm, "camera_set_pos",              nat_camera_set_pos);
    ok &= si_register_native(vm, "camera_set_target",           nat_camera_set_target);
    ok &= si_register_native(vm, "camera_set_fov",              nat_camera_set_fov);
    ok &= si_register_native(vm, "camera_screen_to_world_ray",  nat_camera_screen_to_world_ray);
    ok &= si_register_native(vm, "camera_world_to_screen",      nat_camera_world_to_screen);

    /* I. Áudio */
    ok &= si_register_native(vm, "audio_play_2d",         nat_audio_play_2d);
    ok &= si_register_native(vm, "audio_play_3d",         nat_audio_play_3d);
    ok &= si_register_native(vm, "audio_play_music",      nat_audio_play_music);
    ok &= si_register_native(vm, "audio_stop_music",      nat_audio_stop_music);

    /* J. Gerenciamento de Cenas e Diagnóstico */
    ok &= si_register_native(vm, "scene_load",            nat_scene_load);
    ok &= si_register_native(vm, "scene_get_current",     nat_scene_get_current);
    ok &= si_register_native(vm, "debug_log",             nat_debug_log);
    ok &= si_register_native(vm, "debug_warn",            nat_debug_warn);
    ok &= si_register_native(vm, "debug_error",           nat_debug_error);
    ok &= si_register_native(vm, "debug_draw_line",       nat_debug_draw_line);

    return ok;
}
