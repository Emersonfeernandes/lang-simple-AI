#ifndef SI_STDLIB_H
#define SI_STDLIB_H

#include "si_common.h"
#include "si_vm.h"
#include "si_physics.h"

/* ============================================================================
 * Metadados de Assinaturas Nativas (Tipagem Estática em Tempo de Compilação)
 * ============================================================================ */
#define SI_NATIVE_MAX_PARAMS 6

typedef struct {
    const char* name;
    SiType      return_type;
    int         param_count;   /* -1 = variádica (ex: print) */
    SiType      params[SI_NATIVE_MAX_PARAMS];
} SiNativeSig;

/* Consulta assinatura de função nativa embutida (NULL se for nativa customizada) */
const SiNativeSig* si_stdlib_lookup_sig(const char* name, uint32_t name_len);

/* ============================================================================
 * Contexto da Game Engine (Zero Alocação Dinâmica — Pool Estático + Handles)
 * ============================================================================ */
#define SI_ENGINE_MAX_ENTITIES    256
#define SI_ENGINE_MAX_DEBUG_LINES 256
#define SI_ENGINE_MAX_KEYS        512
#define SI_ENGINE_MAX_MOUSE_BTN   8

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
    float    radius;          /* Raio de colisão padrão para raycast/overlap */
    SiHandle parent;

    bool     pending_destroy;
    float    destroy_timer;
} SiEntitySlot;

typedef struct SiEngineContext {
    /* Tempo */
    float        delta_time;
    float        elapsed_time;
    float        time_scale;

    /* PRNG determinístico (xorshift32) */
    uint32_t     rng_state;

    /* Pool estático de entidades com Generational Handles */
    SiEntitySlot entities[SI_ENGINE_MAX_ENTITIES];

    /* Entrada (preenchida pelo motor hospedeiro, ex: Raylib, a cada frame) */
    bool         keys_down[SI_ENGINE_MAX_KEYS];
    bool         keys_pressed[SI_ENGINE_MAX_KEYS];
    bool         keys_released[SI_ENGINE_MAX_KEYS];
    SiVec2       mouse_pos;
    bool         mouse_buttons[SI_ENGINE_MAX_MOUSE_BTN];
    float        axis_horizontal;
    float        axis_vertical;

    /* Câmera ativa */
    SiVec3       cam_pos;
    SiVec3       cam_target;
    float        cam_fov;
    float        screen_width;
    float        screen_height;

    /* Áudio e Cena */
    char         current_music[64];
    bool         music_playing;
    char         current_scene[64];

    /* Fila de linhas de debug visual 3D (zero malloc) */
    SiDebugLine      debug_lines[SI_ENGINE_MAX_DEBUG_LINES];
    int              debug_line_count;
    bool             headless_log; /* true no CLI simple.exe; false no Raylib 3D */

    /* Backend plugável de Física (padrão em C puro; substituível por JoltC/ODE/Box2D) */
    SiPhysicsBackend physics;
} SiEngineContext;

/* Inicializa o contexto da engine (sem malloc) */
void     si_engine_init(SiEngineContext* ctx);

/* Substitui o backend de física em runtime (ex: acoplar JoltC, ODE ou Box2D) */
void     si_engine_set_physics(SiEngineContext* ctx, SiPhysicsBackend backend);

/* Avança timers da engine (elapsed_time, destruição agendada, física simples) */
void     si_engine_update(SiEngineContext* ctx, float raw_delta_time);

/* Helper em C para criar entidades diretamente do motor (ex: "Player") */
SiHandle si_engine_create_entity(SiEngineContext* ctx, const char* name,
                                 const char* tag, SiVec3 pos, SiQuat rot);

/* Resolve um handle geracional para o slot da entidade (NULL se inválido) */
SiEntitySlot* si_engine_get_entity(SiEngineContext* ctx, SiHandle handle);

/* Calcula posição global considerando hierarquia de parent */
SiVec3   si_engine_get_world_pos(SiEngineContext* ctx, SiHandle handle);

/* Rotaciona um vetor 3D por um quatérnio (útil para renderizar vetor frontal) */
SiVec3   si_quat_rotate_vec3(SiQuat q, SiVec3 v);

/* Registra toda a Biblioteca Padrão Nativa (.si Runtime API) na VM */
bool     si_stdlib_register_all(SiVM* vm);

#endif /* SI_STDLIB_H */
