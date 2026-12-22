#include "si_physics.h"
#include "si_stdlib.h"

#include <math.h>
#include <stddef.h>

static SiVec3 pv3_sub(SiVec3 a, SiVec3 b) {
    SiVec3 r = { a.x - b.x, a.y - b.y, a.z - b.z };
    return r;
}

static float pv3_dot(SiVec3 a, SiVec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static float pv3_len(SiVec3 v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static SiVec3 pv3_norm(SiVec3 v) {
    float len = pv3_len(v);
    if (len < 1e-6f) {
        SiVec3 z = { 0.0f, 0.0f, 0.0f };
        return z;
    }
    SiVec3 r = { v.x / len, v.y / len, v.z / len };
    return r;
}

static inline SiHandle p_make_handle(uint16_t idx, uint16_t gen) {
    return ((uint32_t)gen << 16) | (uint32_t)(idx + 1U);
}

/* ============================================================================
 * Default Pure-C Physics Backend (Zero Dependencies / Zero malloc)
 * ============================================================================ */

static void default_step(SiEngineContext* ctx, void* user_data, float dt) {
    (void)user_data;
    if (!ctx) return;

    for (uint32_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;
        e->pos.x += e->velocity.x * dt;
        e->pos.y += e->velocity.y * dt;
        e->pos.z += e->velocity.z * dt;
    }
}

static void default_add_force(SiEngineContext* ctx, void* user_data,
                              SiHandle handle, SiVec3 force, int mode) {
    (void)user_data;
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (!e) return;

    /* mode == 1: instant impulse; mode == 0: continuous force (* dt) */
    float scale = (mode == 1) ? 1.0f : (ctx ? ctx->delta_time : 0.016f);
    e->velocity.x += force.x * scale;
    e->velocity.y += force.y * scale;
    e->velocity.z += force.z * scale;
}

static void default_set_velocity(SiEngineContext* ctx, void* user_data,
                                 SiHandle handle, SiVec3 vel) {
    (void)user_data;
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (e) e->velocity = vel;
}

static SiVec3 default_get_velocity(SiEngineContext* ctx, void* user_data,
                                   SiHandle handle) {
    (void)user_data;
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (!e) return (SiVec3){ 0.0f, 0.0f, 0.0f };
    return e->velocity;
}

static bool default_raycast(SiEngineContext* ctx, void* user_data,
                            SiVec3 origin, SiVec3 dir, float max_dist,
                            SiHandle* out_entity, SiVec3* out_point) {
    (void)user_data;
    if (!ctx) return false;

    SiVec3 d = pv3_norm(dir);
    if (pv3_len(d) < 1e-6f) return false;

    float closest_t = max_dist;
    SiHandle hit_handle = SI_HANDLE_NULL;
    bool hit = false;

    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;

        /* Ray vs Sphere intersection */
        SiVec3 oc = pv3_sub(origin, e->pos);
        float b = pv3_dot(oc, d);
        float c = pv3_dot(oc, oc) - e->radius * e->radius;
        if (c < 0.0f) continue;

        float disc = b * b - c;
        if (disc < 0.0f) continue;

        float t = -b - sqrtf(disc);
        if (t > 0.001f && t <= closest_t) {
            closest_t = t;
            hit_handle = p_make_handle(i, e->generation);
            hit = true;
        }
    }

    if (hit) {
        if (out_entity) *out_entity = hit_handle;
        if (out_point) {
            out_point->x = origin.x + d.x * closest_t;
            out_point->y = origin.y + d.y * closest_t;
            out_point->z = origin.z + d.z * closest_t;
        }
    }
    return hit;
}

static int default_overlap_sphere(SiEngineContext* ctx, void* user_data,
                                  SiVec3 center, float radius) {
    (void)user_data;
    if (!ctx) return 0;

    int count = 0;
    for (uint32_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;
        float dist = pv3_len(pv3_sub(e->pos, center));
        if (dist <= radius + e->radius) count++;
    }
    return count;
}

SiPhysicsBackend si_physics_default_backend(void) {
    SiPhysicsBackend b;
    b.user_data         = nullptr;
    b.step              = default_step;
    b.on_entity_spawn   = nullptr;
    b.on_entity_destroy = nullptr;
    b.add_force         = default_add_force;
    b.set_velocity      = default_set_velocity;
    b.get_velocity      = default_get_velocity;
    b.raycast           = default_raycast;
    b.overlap_sphere    = default_overlap_sphere;
    return b;
}
