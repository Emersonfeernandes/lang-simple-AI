#ifndef SI_PHYSICS_H
#define SI_PHYSICS_H

#include "si_common.h"

/* Forward declaration para evitar dependência circular */
typedef struct SiEngineContext SiEngineContext;

/*
 * Interface plugável de Física (vtable em C puro — zero malloc em runtime).
 *
 * Por padrão, SiEngineContext usa si_physics_default_backend() (cinemática +
 * raycast raio-vs-esfera sem dependências externas).
 *
 * Para acoplar JoltC (3D), ODE (3D) ou Box2D (2D), basta preencher os ponteiros
 * desta struct e registrar via si_engine_set_physics(&engine, backend).
 * Nenhum script .si, compilador ou instrução da VM precisa ser alterado.
 */
typedef struct {
    void* user_data; /* Contexto do motor externo (ex: JPH_PhysicsSystem*, dWorldID, b2WorldId*) */

    /* Sincronização automática de ciclo de vida e passo da simulação */
    void   (*step)(SiEngineContext* ctx, void* user_data, float dt);
    void   (*on_entity_spawn)(SiEngineContext* ctx, void* user_data, SiHandle handle);
    void   (*on_entity_destroy)(SiEngineContext* ctx, void* user_data, SiHandle handle);

    /* Operações chamadas pelas nativas physics_* da linguagem .si */
    void   (*add_force)(SiEngineContext* ctx, void* user_data, SiHandle handle, SiVec3 force, int mode);
    void   (*set_velocity)(SiEngineContext* ctx, void* user_data, SiHandle handle, SiVec3 vel);
    SiVec3 (*get_velocity)(SiEngineContext* ctx, void* user_data, SiHandle handle);
    bool   (*raycast)(SiEngineContext* ctx, void* user_data, SiVec3 origin, SiVec3 dir,
                      float max_dist, SiHandle* out_entity, SiVec3* out_point);
    int    (*overlap_sphere)(SiEngineContext* ctx, void* user_data, SiVec3 center, float radius);
} SiPhysicsBackend;

/* Retorna o backend padrão em C puro (zero dependências externas) */
SiPhysicsBackend si_physics_default_backend(void);

#endif /* SI_PHYSICS_H */
