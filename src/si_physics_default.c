#include "si_physics.h"
#include "si_stdlib.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

/* ============================================================================
 * Static 3D Spatial Hash Grid Broadphase (Zero Malloc, O(1) Average Lookup)
 * ============================================================================ */

#define SI_HASH_BUCKETS   256
#define SI_HASH_MASK      (SI_HASH_BUCKETS - 1)
#define SI_HASH_CELL_SIZE 4.0f

typedef struct {
    int16_t head[SI_HASH_BUCKETS];
    int16_t next[SI_ENGINE_MAX_ENTITIES];
    bool    built;
} SiSpatialHash;

static SiSpatialHash g_spatial_hash;

static inline int32_t cell_coord(float v) {
    return (int32_t)floorf(v / SI_HASH_CELL_SIZE);
}

static inline uint32_t hash_cell(int32_t cx, int32_t cy, int32_t cz) {
    uint32_t h = (uint32_t)cx * 73856093U ^
                 (uint32_t)cy * 19349663U ^
                 (uint32_t)cz * 83492791U;
    return h & SI_HASH_MASK;
}

static void spatial_hash_rebuild(const SiEngineContext* ctx) {
    for (int i = 0; i < SI_HASH_BUCKETS; i++) g_spatial_hash.head[i] = -1;
    for (int i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) g_spatial_hash.next[i] = -1;
    if (!ctx) return;

    for (int16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        const SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;
        uint32_t b = hash_cell(cell_coord(e->pos.x), cell_coord(e->pos.y), cell_coord(e->pos.z));
        g_spatial_hash.next[i] = g_spatial_hash.head[b];
        g_spatial_hash.head[b] = i;
    }
    g_spatial_hash.built = true;
}

static SiVec3 pv3_sub(SiVec3 a, SiVec3 b) {
    return (SiVec3){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static float pv3_dot(SiVec3 a, SiVec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static float pv3_len(SiVec3 v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static SiVec3 pv3_norm(SiVec3 v) {
    float len = pv3_len(v);
    if (len < 1e-6f) return (SiVec3){ 0.0f, 0.0f, 0.0f };
    return (SiVec3){ v.x / len, v.y / len, v.z / len };
}

static inline SiHandle p_make_handle(uint16_t idx, uint16_t gen) {
    return ((uint32_t)gen << 16) | (uint32_t)(idx + 1U);
}

/* ============================================================================
 * Default Pure-C23 Physics Backend (Spatial Hash Broadphase, Zero Malloc)
 * ============================================================================ */

static void default_step(SiEngineContext* ctx, void*, float dt) {
    if (!ctx) return;

    for (uint32_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;
        if (e->use_gravity) {
            e->velocity.x += ctx->gravity.x * dt;
            e->velocity.y += ctx->gravity.y * dt;
            e->velocity.z += ctx->gravity.z * dt;
        }
        e->pos.x += e->velocity.x * dt;
        e->pos.y += e->velocity.y * dt;
        e->pos.z += e->velocity.z * dt;
        if (e->use_gravity && e->pos.y < 0.0f) {
            e->pos.y = 0.0f;
            if (e->velocity.y < 0.0f) e->velocity.y = 0.0f;
        }
    }

    spatial_hash_rebuild(ctx);
}

static void default_add_force(SiEngineContext* ctx, void*,
                              SiHandle handle, SiVec3 force, int mode) {
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (!e) return;

    /* mode == 1: instant impulse; mode == 0: continuous force (* dt) */
    float scale = (mode == 1) ? 1.0f : (ctx ? ctx->delta_time : 0.016f);
    e->velocity.x += force.x * scale;
    e->velocity.y += force.y * scale;
    e->velocity.z += force.z * scale;
}

static void default_set_velocity(SiEngineContext* ctx, void*,
                                 SiHandle handle, SiVec3 vel) {
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (e) e->velocity = vel;
}

static SiVec3 default_get_velocity(SiEngineContext* ctx, void*, SiHandle handle) {
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (!e) return (SiVec3){ 0.0f, 0.0f, 0.0f };
    return e->velocity;
}

static bool default_raycast(SiEngineContext* ctx, void*,
                            SiVec3 origin, SiVec3 dir, float max_dist,
                            SiHandle* out_entity, SiVec3* out_point) {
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

static int default_overlap_sphere(SiEngineContext* ctx, void*,
                                  SiVec3 center, float radius) {
    if (!ctx) return 0;
    if (!g_spatial_hash.built) spatial_hash_rebuild(ctx);

    /* Query only nearby spatial hash cells (O(1) average time) */
    float pad = radius + 2.0f;
    int32_t minx = cell_coord(center.x - pad), maxx = cell_coord(center.x + pad);
    int32_t miny = cell_coord(center.y - pad), maxy = cell_coord(center.y + pad);
    int32_t minz = cell_coord(center.z - pad), maxz = cell_coord(center.z + pad);

    /* Fallback to linear scan if query volume spans too many cells */
    if ((maxx - minx + 1) * (maxy - miny + 1) * (maxz - minz + 1) > 64) {
        int count = 0;
        for (uint32_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
            SiEntitySlot* e = &ctx->entities[i];
            if (!e->occupied || !e->active) continue;
            if (pv3_len(pv3_sub(e->pos, center)) <= radius + e->radius) count++;
        }
        return count;
    }

    uint8_t visited[SI_ENGINE_MAX_ENTITIES] = {};
    int count = 0;
    for (int32_t cx = minx; cx <= maxx; cx++) {
        for (int32_t cy = miny; cy <= maxy; cy++) {
            for (int32_t cz = minz; cz <= maxz; cz++) {
                uint32_t b = hash_cell(cx, cy, cz);
                for (int16_t idx = g_spatial_hash.head[b]; idx >= 0; idx = g_spatial_hash.next[idx]) {
                    if (visited[idx]) continue;
                    visited[idx] = 1;
                    const SiEntitySlot* e = &ctx->entities[idx];
                    if (!e->occupied || !e->active) continue;
                    if (pv3_len(pv3_sub(e->pos, center)) <= radius + e->radius) {
                        count++;
                    }
                }
            }
        }
    }
    return count;
}

SiPhysicsBackend si_physics_default_backend(void) {
    g_spatial_hash.built = false;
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
