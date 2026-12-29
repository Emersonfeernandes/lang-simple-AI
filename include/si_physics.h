#ifndef SI_PHYSICS_H
#define SI_PHYSICS_H

#include "si_common.h"

/* Forward declaration to avoid circular dependency */
typedef struct SiEngineContext SiEngineContext;

/*
 * Pluggable Physics Interface (pure-C vtable — zero malloc at runtime).
 *
 * By default, SiEngineContext uses si_physics_default_backend() (kinematics +
 * ray-vs-sphere raycast with zero external dependencies).
 *
 * To integrate JoltC (3D), ODE (3D), or Box2D (2D), populate the function
 * pointers in this struct and register via si_engine_set_physics(&engine, backend).
 * No .si scripts, compiler code, or VM instructions need to change.
 */
typedef struct {
    void* user_data; /* External physics world context (e.g. JPH_PhysicsSystem*, dWorldID, b2WorldId*) */

    /* Automatic lifecycle synchronization and simulation step */
    void   (*step)(SiEngineContext* ctx, void* user_data, float dt);
    void   (*on_entity_spawn)(SiEngineContext* ctx, void* user_data, SiHandle handle);
    void   (*on_entity_destroy)(SiEngineContext* ctx, void* user_data, SiHandle handle);

    /* Operations invoked by .si physics_* natives */
    void   (*add_force)(SiEngineContext* ctx, void* user_data, SiHandle handle, SiVec3 force, int mode);
    void   (*set_velocity)(SiEngineContext* ctx, void* user_data, SiHandle handle, SiVec3 vel);
    SiVec3 (*get_velocity)(SiEngineContext* ctx, void* user_data, SiHandle handle);
    bool   (*raycast)(SiEngineContext* ctx, void* user_data, SiVec3 origin, SiVec3 dir,
                      float max_dist, SiHandle* out_entity, SiVec3* out_point);
    int    (*overlap_sphere)(SiEngineContext* ctx, void* user_data, SiVec3 center, float radius);
} SiPhysicsBackend;

/* Returns the default pure-C physics backend (zero external dependencies) */
SiPhysicsBackend si_physics_default_backend(void);

/* Returns the optional Jolt Physics (JoltC) backend (delegates to default unless -DSI_USE_JOLT) */
SiPhysicsBackend si_physics_jolt_backend(void);

#endif /* SI_PHYSICS_H */
