#ifndef SI_VM_H
#define SI_VM_H

#include "si_common.h"
#include <stdbool.h>

typedef struct SiVM SiVM;

/* Assinatura de funções nativas em C registráveis na VM */
typedef SiValue (*SiNativeFn)(SiVM* vm, int arg_count, SiValue* args);

typedef enum {
    SI_VM_READY = 0,    /* Carregada e pronta para iniciar                    */
    SI_VM_RUNNING,      /* Em execução                                        */
    SI_VM_WAITING,      /* Pausada em corrotina (comando wait)                */
    SI_VM_FINISHED,     /* Script chegou ao OP_HALT com sucesso               */
    SI_VM_ERROR         /* Erro em tempo de execução (ex: loop infinito)      */
} SiVMState;

typedef struct {
    char       name[SI_NATIVE_NAME_MAX];
    SiNativeFn fn;
} SiNativeEntry;

/* Frame de execução na Call Stack (suporta fn, recursão e wait() aninhado) */
typedef struct {
    uint32_t return_ip;
    int32_t  base_sp;
    bool     discard_return; /* true para callbacks de eventos (Event Bus) */
} SiCallFrame;

/* Pool estático de arrays fixos (zero malloc) */
typedef struct {
    SiValue items[SI_MAX_ARRAY_LEN];
    int     length;
} SiArraySlot;

/* Pool estático de instâncias de struct (zero malloc) */
typedef struct {
    uint8_t def_idx;
    SiValue fields[SI_MAX_STRUCT_FIELDS];
} SiStructSlot;

/*
 * Instância da Máquina Virtual .si (v0.2).
 * Toda a memória de execução (pilha, call frames, arrays, structs, ring-buffer
 * de strings e tabela de nativas) é pré-alocada estaticamente — ZERO malloc
 * em si_vm_step().
 */
struct SiVM {
    const SiChunk* chunk;

    /* Registradores de estado da corrotina */
    uint32_t       ip;                          /* Instruction Pointer        */
    int32_t        sp;                          /* Stack Pointer              */
    float          wait_timer;                  /* Timer restante do wait()   */
    SiVMState      state;

    /* Pilha de valores e Call Stack */
    SiValue        stack[SI_STACK_MAX];
    SiCallFrame    frames[SI_FRAMES_MAX];
    int32_t        frame_count;

    /* Pools pré-alocados (zero malloc durante o game loop) */
    SiArraySlot    arrays[SI_MAX_ARRAYS];
    int32_t        array_count;
    SiStructSlot   structs[SI_MAX_STRUCTS];
    int32_t        struct_count;
    char           temp_strings[SI_TEMP_STR_SLOTS][SI_TEMP_STR_LEN];
    int32_t        temp_str_cursor;

    /* Registro dinâmico de funções nativas e tabela vinculada O(1) */
    SiNativeEntry  natives[SI_NATIVES_MAX];
    uint32_t       native_count;
    SiNativeFn     bound_natives[SI_NATIVES_MAX];

    /* Proteção contra loops infinitos */
    uint32_t       instruction_budget;

    /* Ponteiro opcional para o contexto da Game Engine (ex: SiEngineContext*) */
    void*          user_data;

    /* Diagnóstico de erro */
    char           error_msg[256];
};

/* Inicializa a VM e pré-registra as funções nativas 'print' e 'wait' */
void      si_vm_init(SiVM* vm);

/* Registra dinamicamente uma função C acessível pelos scripts .si */
bool      si_register_native(SiVM* vm, const char* name, SiNativeFn fn);

/* Vincula um SiChunk compilado à VM e resolve ponteiros nativos em O(1) */
bool      si_vm_load(SiVM* vm, const SiChunk* chunk);

/* Empurra uma chamada de callback 'fn' na Call Stack (usado pelo Event Bus) */
bool      si_vm_invoke_callback(SiVM* vm, int func_idx, SiValue payload, bool has_payload);

/* Avança a execução do script em um frame do game loop (zero malloc) */
SiVMState si_vm_step(SiVM* vm, float delta_time);

#endif /* SI_VM_H */
