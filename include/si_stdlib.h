#ifndef SI_STDLIB_H
#define SI_STDLIB_H

#include "si_common.h"
#include "si_vm.h"
#include "si_physics.h"
#include "si_gfx_backend.h"

/* ============================================================================
 * Native Signature Metadata (Compile-Time Static Type Checking)
 * ============================================================================ */
#define SI_NATIVE_MAX_PARAMS 6

typedef struct {
    const char* name;
    SiType      return_type;
    int         param_count;   /* -1 = variadic (e.g. print) */
    SiType      params[SI_NATIVE_MAX_PARAMS];
} SiNativeSig;

/* Looks up a built-in native signature (returns NULL for custom C natives) */
const SiNativeSig* si_stdlib_lookup_sig(const char* name, uint32_t name_len);

/* ============================================================================
 * Game Engine Context (Zero Dynamic Allocation — Static Pools + Handles)
 * ============================================================================ */
#define SI_ENGINE_MAX_ENTITIES    256
#define SI_ENGINE_MAX_DEBUG_LINES 2048
#define SI_ENGINE_MAX_KEYS        512
#define SI_ENGINE_MAX_MOUSE_BTN   8
#define SI_ENTITY_MAX_COMPONENTS  8
#define SI_MAX_ACTORS             64
#define SI_MAX_ANIMATORS          64
#define SI_ANIMATOR_MAX_STATES    12

typedef struct {
    bool     used;
    SiHandle entity;
    float    radius;
    float    height;
    float    step_height;
    float    gravity;
    float    vel_y;
    bool     grounded;
    SiVec3   velocity;
} SiActorSlot;

typedef struct {
    char     name[32];
    SiHandle anim_set;
    int      clip_idx;
    int      frame_count;
    float    fps;
    bool     loop;
} SiAnimatorState;

typedef struct {
    bool            used;
    SiHandle        entity;
    SiHandle        model;
    SiAnimatorState states[SI_ANIMATOR_MAX_STATES];
    int             state_count;
    int             current_state;
    int             prev_state;
    float           time_cur;
    float           time_prev;
    float           blend_duration;
    float           blend_elapsed;
    float           speed;
} SiAnimatorSlot;

typedef struct {
    SiVec3  start;
    SiVec3  end;
    SiColor color;
    float   time_left;
} SiDebugLine;

typedef struct {
    bool     occupied;
    bool     active;
    uint16_t generation;

    char     name[64];
    char     tag[32];

    SiVec3   pos;
    SiQuat   rot;
    SiVec3   scale;
    SiVec3   velocity;
    SiColor  tint;
    float    radius;          /* Default collision radius for raycast/overlap */
    bool     use_gravity;     /* Unity Rigidbody.useGravity equivalent */
    SiHandle parent;

    bool     pending_destroy;
    float    destroy_timer;

    /* Static component attachment list (zero malloc) */
    char     components[SI_ENTITY_MAX_COMPONENTS][32];
    int      component_count;
} SiEntitySlot;

typedef struct SiEngineContext {
    /* Time */
    float        delta_time;
    float        elapsed_time;
    float        time_scale;

    /* Deterministic PRNG (xorshift32) */
    uint32_t     rng_state;

    /* Static entity pool backed by Generational Handles */
    SiEntitySlot entities[SI_ENGINE_MAX_ENTITIES];

    /* Input state (populated by host engine, e.g. Raylib, each frame) */
    bool         keys_down[SI_ENGINE_MAX_KEYS];
    bool         keys_pressed[SI_ENGINE_MAX_KEYS];
    bool         keys_released[SI_ENGINE_MAX_KEYS];
    SiVec2       mouse_pos;
    bool         mouse_buttons[SI_ENGINE_MAX_MOUSE_BTN];
    float        axis_horizontal;
    float        axis_vertical;

    /* Active camera */
    SiVec3       cam_pos;
    SiVec3       cam_target;
    float        cam_fov;
    float        screen_width;
    float        screen_height;

    /* Audio and Scene */
    char         current_music[64];
    bool         music_playing;
    char         current_scene[64];

    /* 3D visual debug line queue (zero malloc) */
    SiDebugLine      debug_lines[SI_ENGINE_MAX_DEBUG_LINES];
    int              debug_line_count;
    bool             headless_log; /* true in CLI simple.exe; false in Raylib 3D */

    /* Pluggable Physics backend (pure-C default; replaceable with JoltC/ODE/Box2D) */
    SiVec3           gravity; /* Global gravity vector (default: 0, -9.81, 0) */
    SiPhysicsBackend physics;

    /* Pluggable Graphics/Window/Resources/2D/3D backend (NULL/zero in headless CLI) */
    SiGfxBackend     gfx;

    /* ActorController static pool (capsule collision + ground/ramp/step-up + gravity, zero malloc) */
    SiHandle         actor_ground_model;
    SiVec3           actor_ground_pos;
    SiVec3           actor_ground_scale;
    SiActorSlot      actors[SI_MAX_ACTORS];

    /* Animator static pool (named skeletal states + automatic SLERP crossfade, zero malloc) */
    SiAnimatorSlot   animators[SI_MAX_ANIMATORS];
} SiEngineContext;

/* Initializes the engine context (zero malloc) */
void     si_engine_init(SiEngineContext* ctx);

/* Replaces the physics backend at runtime (e.g. attach JoltC, ODE, or Box2D) */
void     si_engine_set_physics(SiEngineContext* ctx, SiPhysicsBackend backend);

/* Advances engine timers (elapsed_time, scheduled destroys, physics step) */
void     si_engine_update(SiEngineContext* ctx, float raw_delta_time);

/* C helper to spawn entities directly from host code (e.g. "Player") */
SiHandle si_engine_create_entity(SiEngineContext* ctx, const char* name,
                                 const char* tag, SiVec3 pos, SiQuat rot);

/* Resolves a generational handle to its entity slot (NULL if invalid) */
SiEntitySlot* si_engine_get_entity(SiEngineContext* ctx, SiHandle handle);

/* Computes world position taking parent hierarchy into account */
SiVec3   si_engine_get_world_pos(SiEngineContext* ctx, SiHandle handle);

/* Rotates a 3D vector by a quaternion (useful for rendering forward vectors) */
SiVec3   si_quat_rotate_vec3(SiQuat q, SiVec3 v);

/* Registers the entire Standard Native Library (.si Runtime API) in the VM */
bool     si_stdlib_register_all(SiVM* vm);

#endif /* SI_STDLIB_H */
