#include "si_physics.h"
#include "si_stdlib.h"

/* ============================================================================
 * Optional Jolt Physics (JoltC) Backend Bridge — vendor/joltc/
 *
 * Build with:
 *   make USE_JOLT=1
 *
 * When SI_USE_JOLT is NOT defined (default zero-dependency build), this module
 * cleanly delegates to the built-in C23 Spatial Hash Grid backend.
 * ============================================================================ */

#ifdef SI_USE_JOLT

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include <joltc.h>
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include <math.h>
#include <string.h>

#define SI_HANDLE_INDEX(h) ((uint16_t)((h) & 0xFFFFu))

enum : uint32_t {
    SI_JOLT_LAYER_STATIC = 0,
    SI_JOLT_LAYER_MOVING = 1,
    SI_JOLT_LAYER_COUNT  = 2
};

typedef struct {
    bool               initialized;
    JPH_JobSystem*     job_system;
    JPH_TempAllocator* temp_allocator;
    JPH_PhysicsSystem* system;
    JPH_BodyInterface* body_iface;

    bool               has_body[SI_ENGINE_MAX_ENTITIES];
    JPH_BodyID         body_ids[SI_ENGINE_MAX_ENTITIES];
    SiVec3             last_pos[SI_ENGINE_MAX_ENTITIES];
} SiJoltWorld;

static SiJoltWorld g_jolt;
static bool        g_jolt_global_init = false;

static void jolt_ensure_init(void) {
    if (g_jolt.initialized) return;

    if (!g_jolt_global_init) {
        JPH_RegisterDefaultAllocator();
        JPH_CreateFactory();
        JPH_RegisterTypes();
        g_jolt_global_init = true;
    }

    memset(&g_jolt, 0, sizeof(g_jolt));

    JPH_ObjectLayerPairFilter* obj_filter =
        JPH_ObjectLayerPairFilterTable_Create(SI_JOLT_LAYER_COUNT);
    JPH_ObjectLayerPairFilterTable_EnableCollision(obj_filter, SI_JOLT_LAYER_STATIC, SI_JOLT_LAYER_MOVING);
    JPH_ObjectLayerPairFilterTable_EnableCollision(obj_filter, SI_JOLT_LAYER_MOVING, SI_JOLT_LAYER_MOVING);

    JPH_BroadPhaseLayerInterface* bp_iface =
        JPH_BroadPhaseLayerInterfaceTable_Create(SI_JOLT_LAYER_COUNT, SI_JOLT_LAYER_COUNT);
    JPH_BroadPhaseLayerInterfaceTable_MapObjectToBroadPhaseLayer(bp_iface, SI_JOLT_LAYER_STATIC, 0);
    JPH_BroadPhaseLayerInterfaceTable_MapObjectToBroadPhaseLayer(bp_iface, SI_JOLT_LAYER_MOVING, 1);

    JPH_ObjectVsBroadPhaseLayerFilter* obj_vs_bp =
        JPH_ObjectVsBroadPhaseLayerFilterTable_Create(bp_iface, SI_JOLT_LAYER_COUNT,
                                                      obj_filter, SI_JOLT_LAYER_COUNT);

    JPH_PhysicsSystemSettings settings;
    memset(&settings, 0, sizeof(settings));
    settings.maxBodies                     = 1024;
    settings.numBodyMutexes                = 0;
    settings.maxBodyPairs                  = 4096;
    settings.maxContactConstraints         = 2048;
    settings.broadPhaseLayerInterface      = bp_iface;
    settings.objectLayerPairFilter         = obj_filter;
    settings.objectVsBroadPhaseLayerFilter = obj_vs_bp;

    g_jolt.job_system     = JPH_JobSystemThreadPool_Create(nullptr);
    g_jolt.temp_allocator = JPH_TempAllocatorImpl_Create(10u * 1024u * 1024u);
    g_jolt.system         = JPH_PhysicsSystem_Create(&settings);
    g_jolt.body_iface     = JPH_PhysicsSystem_GetBodyInterface(g_jolt.system);

    /* Add an infinite-like static ground box at y = 0 (top surface at y = 0.0) */
    JPH_Vec3 floor_half = { 2000.0f, 1.0f, 2000.0f };
    JPH_BoxShape* floor_shape = JPH_BoxShape_Create(&floor_half, JPH_DEFAULT_CONVEX_RADIUS);
    JPH_RVec3 floor_pos = { 0.0f, -1.0f, 0.0f };
    JPH_Quat  floor_rot = { 0.0f, 0.0f, 0.0f, 1.0f };
    JPH_BodyCreationSettings* fcs = JPH_BodyCreationSettings_Create3(
        (const JPH_Shape*)floor_shape, &floor_pos, &floor_rot,
        JPH_MotionType_Static, SI_JOLT_LAYER_STATIC);
    JPH_BodyID fid = JPH_BodyInterface_CreateAndAddBody(g_jolt.body_iface, fcs, JPH_Activation_DontActivate);
    JPH_BodyInterface_SetUserData(g_jolt.body_iface, fid, 0u);
    JPH_BodyCreationSettings_Destroy(fcs);
    JPH_Shape_Destroy((JPH_Shape*)floor_shape);

    g_jolt.initialized = true;
}

static void jolt_on_spawn(SiEngineContext* ctx, void*, SiHandle handle) {
    jolt_ensure_init();
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    if (!e || !g_jolt.body_iface) return;

    uint16_t idx = SI_HANDLE_INDEX(handle);
    if (idx >= SI_ENGINE_MAX_ENTITIES) return;
    if (g_jolt.has_body[idx]) {
        JPH_BodyInterface_RemoveAndDestroyBody(g_jolt.body_iface, g_jolt.body_ids[idx]);
        g_jolt.has_body[idx] = false;
    }

    float r = e->radius > 0.05f ? e->radius : 0.5f;
    JPH_SphereShape* sphere = JPH_SphereShape_Create(r);
    JPH_RVec3 pos = { e->pos.x, e->pos.y, e->pos.z };
    JPH_Quat  rot = { e->rot.x, e->rot.y, e->rot.z, e->rot.w };
    JPH_BodyCreationSettings* bcs = JPH_BodyCreationSettings_Create3(
        (const JPH_Shape*)sphere, &pos, &rot,
        JPH_MotionType_Dynamic, SI_JOLT_LAYER_MOVING);

    JPH_BodyID bid = JPH_BodyInterface_CreateAndAddBody(g_jolt.body_iface, bcs, JPH_Activation_Activate);
    JPH_BodyInterface_SetGravityFactor(g_jolt.body_iface, bid, e->use_gravity ? 1.0f : 0.0f);
    JPH_BodyInterface_SetUserData(g_jolt.body_iface, bid, (uint64_t)handle);

    JPH_BodyCreationSettings_Destroy(bcs);
    JPH_Shape_Destroy((JPH_Shape*)sphere);

    g_jolt.has_body[idx] = true;
    g_jolt.body_ids[idx] = bid;
    g_jolt.last_pos[idx] = e->pos;
}

static void jolt_on_destroy(SiEngineContext*, void*, SiHandle handle) {
    if (!g_jolt.initialized || !g_jolt.body_iface) return;
    uint16_t idx = SI_HANDLE_INDEX(handle);
    if (idx < SI_ENGINE_MAX_ENTITIES && g_jolt.has_body[idx]) {
        JPH_BodyInterface_RemoveAndDestroyBody(g_jolt.body_iface, g_jolt.body_ids[idx]);
        g_jolt.has_body[idx] = false;
    }
}

static void jolt_step(SiEngineContext* ctx, void*, float dt) {
    jolt_ensure_init();
    if (!ctx || !g_jolt.system || !g_jolt.body_iface || dt <= 0.0f) return;

    JPH_Vec3 g = { ctx->gravity.x, ctx->gravity.y, ctx->gravity.z };
    JPH_PhysicsSystem_SetGravity(g_jolt.system, &g);

    /* Sync script-side transform/gravity edits into Jolt before stepping */
    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active || !g_jolt.has_body[i]) continue;

        JPH_BodyID bid = g_jolt.body_ids[i];
        JPH_BodyInterface_SetGravityFactor(g_jolt.body_iface, bid, e->use_gravity ? 1.0f : 0.0f);

        float dx = e->pos.x - g_jolt.last_pos[i].x;
        float dy = e->pos.y - g_jolt.last_pos[i].y;
        float dz = e->pos.z - g_jolt.last_pos[i].z;
        if (dx * dx + dy * dy + dz * dz > 1e-6f) {
            JPH_RVec3 jp = { e->pos.x, e->pos.y, e->pos.z };
            JPH_BodyInterface_SetPosition(g_jolt.body_iface, bid, &jp, JPH_Activation_Activate);
        }
    }

    float step_dt = dt > 0.05f ? 0.05f : dt;
    JPH_PhysicsSystem_Update(g_jolt.system, step_dt, 1, g_jolt.temp_allocator, g_jolt.job_system);

    /* Sync Jolt simulation results back to Simple entities */
    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active || !g_jolt.has_body[i]) continue;

        JPH_BodyID bid = g_jolt.body_ids[i];
        JPH_RVec3 jp = { 0, 0, 0 };
        JPH_Vec3  jv = { 0, 0, 0 };
        JPH_BodyInterface_GetPosition(g_jolt.body_iface, bid, &jp);
        JPH_BodyInterface_GetLinearVelocity(g_jolt.body_iface, bid, &jv);

        e->pos      = (SiVec3){ (float)jp.x, (float)jp.y, (float)jp.z };
        e->velocity = (SiVec3){ jv.x, jv.y, jv.z };
        g_jolt.last_pos[i] = e->pos;
    }
}

static void jolt_add_force(SiEngineContext* ctx, void*, SiHandle handle, SiVec3 force, int mode) {
    jolt_ensure_init();
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    uint16_t idx = SI_HANDLE_INDEX(handle);
    if (!e || idx >= SI_ENGINE_MAX_ENTITIES || !g_jolt.has_body[idx]) return;

    JPH_Vec3 jf = { force.x, force.y, force.z };
    if (mode == 0) {
        JPH_BodyInterface_AddForce(g_jolt.body_iface, g_jolt.body_ids[idx], &jf);
    } else {
        JPH_BodyInterface_AddImpulse(g_jolt.body_iface, g_jolt.body_ids[idx], &jf);
    }
}

static void jolt_set_velocity(SiEngineContext* ctx, void*, SiHandle handle, SiVec3 vel) {
    jolt_ensure_init();
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    uint16_t idx = SI_HANDLE_INDEX(handle);
    if (!e || idx >= SI_ENGINE_MAX_ENTITIES || !g_jolt.has_body[idx]) return;

    e->velocity = vel;
    JPH_Vec3 jv = { vel.x, vel.y, vel.z };
    JPH_BodyInterface_SetLinearVelocity(g_jolt.body_iface, g_jolt.body_ids[idx], &jv);
}

static SiVec3 jolt_get_velocity(SiEngineContext* ctx, void*, SiHandle handle) {
    jolt_ensure_init();
    SiEntitySlot* e = si_engine_get_entity(ctx, handle);
    uint16_t idx = SI_HANDLE_INDEX(handle);
    if (!e || idx >= SI_ENGINE_MAX_ENTITIES || !g_jolt.has_body[idx]) {
        return (SiVec3){ 0.0f, 0.0f, 0.0f };
    }
    JPH_Vec3 jv = { 0, 0, 0 };
    JPH_BodyInterface_GetLinearVelocity(g_jolt.body_iface, g_jolt.body_ids[idx], &jv);
    return (SiVec3){ jv.x, jv.y, jv.z };
}

static bool jolt_raycast(SiEngineContext*, void*, SiVec3 origin, SiVec3 dir,
                         float max_dist, SiHandle* out_entity, SiVec3* out_point) {
    jolt_ensure_init();
    if (!g_jolt.system || !g_jolt.body_iface) return false;

    float len = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (len < 1e-6f || max_dist <= 0.0f) return false;
    float s = max_dist / len;

    JPH_RVec3 ro = { origin.x, origin.y, origin.z };
    JPH_Vec3  rd = { dir.x * s, dir.y * s, dir.z * s };
    JPH_RayCastResult hit;
    memset(&hit, 0, sizeof(hit));

    const JPH_NarrowPhaseQuery* npq = JPH_PhysicsSystem_GetNarrowPhaseQuery(g_jolt.system);
    if (!JPH_NarrowPhaseQuery_CastRay(npq, &ro, &rd, &hit, nullptr, nullptr, nullptr)) {
        return false;
    }

    if (out_entity) {
        *out_entity = (SiHandle)JPH_BodyInterface_GetUserData(g_jolt.body_iface, hit.bodyID);
    }
    if (out_point) {
        *out_point = (SiVec3){
            origin.x + rd.x * hit.fraction,
            origin.y + rd.y * hit.fraction,
            origin.z + rd.z * hit.fraction
        };
    }
    return true;
}

static int jolt_overlap_sphere(SiEngineContext* ctx, void*, SiVec3 center, float radius) {
    if (!ctx) return 0;
    int count = 0;
    for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &ctx->entities[i];
        if (!e->occupied || !e->active) continue;
        float dx = e->pos.x - center.x;
        float dy = e->pos.y - center.y;
        float dz = e->pos.z - center.z;
        float rsum = radius + (e->radius > 0.0f ? e->radius : 0.5f);
        if (dx * dx + dy * dy + dz * dz <= rsum * rsum) count++;
    }
    return count;
}

SiPhysicsBackend si_physics_jolt_backend(void) {
    jolt_ensure_init();
    SiPhysicsBackend b;
    b.user_data         = &g_jolt;
    b.step              = jolt_step;
    b.on_entity_spawn   = jolt_on_spawn;
    b.on_entity_destroy = jolt_on_destroy;
    b.add_force         = jolt_add_force;
    b.set_velocity      = jolt_set_velocity;
    b.get_velocity      = jolt_get_velocity;
    b.raycast           = jolt_raycast;
    b.overlap_sphere    = jolt_overlap_sphere;
    return b;
}

#else

SiPhysicsBackend si_physics_jolt_backend(void) {
    return si_physics_default_backend();
}

#endif /* SI_USE_JOLT */
