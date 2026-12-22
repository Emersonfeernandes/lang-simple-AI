#ifndef SI_VM_H
#define SI_VM_H

#include "si_common.h"
#include <stdbool.h>

typedef struct SiVM SiVM;

/* Signature for native C functions registered in the VM */
typedef SiValue (*SiNativeFn)(SiVM* vm, int arg_count, SiValue* args);

typedef enum {
    SI_VM_READY = 0,    /* Loaded and ready to start                          */
    SI_VM_RUNNING,      /* Currently executing                                */
    SI_VM_WAITING,      /* Paused in coroutine (wait command)                 */
    SI_VM_FINISHED,     /* Script reached OP_HALT cleanly                     */
    SI_VM_ERROR         /* Runtime error (e.g. infinite loop budget exceeded) */
} SiVMState;

typedef struct {
    char       name[SI_NATIVE_NAME_MAX];
    SiNativeFn fn;
} SiNativeEntry;

/* Call stack execution frame (supports fn, recursion, and nested wait()) */
typedef struct {
    uint32_t return_ip;
    int32_t  base_sp;
    bool     discard_return; /* true for Event Bus callbacks */
} SiCallFrame;

/* Static fixed-size array pool (zero malloc) */
typedef struct {
    SiValue items[SI_MAX_ARRAY_LEN];
    int     length;
} SiArraySlot;

/* Static struct instance pool (zero malloc) */
typedef struct {
    uint8_t def_idx;
    SiValue fields[SI_MAX_STRUCT_FIELDS];
} SiStructSlot;

/*
 * Simple (.si) Virtual Machine instance (v0.2).
 * All execution memory (value stack, call frames, arrays, structs, temp string
 * ring buffer, and native table) is statically pre-allocated — ZERO malloc
 * inside si_vm_step().
 */
struct SiVM {
    const SiChunk* chunk;

    /* Coroutine state registers */
    uint32_t       ip;                          /* Instruction Pointer        */
    int32_t        sp;                          /* Stack Pointer              */
    float          wait_timer;                  /* Remaining wait() timer     */
    SiVMState      state;

    /* Value stack and Call Stack */
    SiValue        stack[SI_STACK_MAX];
    SiCallFrame    frames[SI_FRAMES_MAX];
    int32_t        frame_count;

    /* Pre-allocated pools (zero malloc during the game loop) */
    SiArraySlot    arrays[SI_MAX_ARRAYS];
    int32_t        array_count;
    SiStructSlot   structs[SI_MAX_STRUCTS];
    int32_t        struct_count;
    char           temp_strings[SI_TEMP_STR_SLOTS][SI_TEMP_STR_LEN];
    int32_t        temp_str_cursor;

    /* Dynamic native function registry and O(1) bound dispatch table */
    SiNativeEntry  natives[SI_NATIVES_MAX];
    uint32_t       native_count;
    SiNativeFn     bound_natives[SI_NATIVES_MAX];

    /* Infinite-loop protection */
    uint32_t       instruction_budget;

    /* Optional pointer to host game engine context (e.g. SiEngineContext*) */
    void*          user_data;

    /* Error diagnostics */
    char           error_msg[256];
};

/* Initializes the VM and pre-registers built-in 'print' and 'wait' natives */
void      si_vm_init(SiVM* vm);

/* Dynamically registers a C function callable from .si scripts */
[[nodiscard]] bool      si_register_native(SiVM* vm, const char* name, SiNativeFn fn);

/* Binds a compiled SiChunk to the VM and resolves native pointers in O(1) */
[[nodiscard]] bool      si_vm_load(SiVM* vm, const SiChunk* chunk);

/* Pushes an 'fn' callback frame onto the Call Stack (used by Event Bus) */
[[nodiscard]] bool      si_vm_invoke_callback(SiVM* vm, int func_idx, SiValue payload, bool has_payload);

/* Advances script execution by one game-loop frame (zero malloc) */
SiVMState si_vm_step(SiVM* vm, float delta_time);

#endif /* SI_VM_H */
