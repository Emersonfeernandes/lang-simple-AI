#ifndef SI_COMMON_H
#define SI_COMMON_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdalign.h>

/* ============================================================================
 * VM limits and configuration constants (static allocation / zero malloc)
 * ============================================================================ */
#define SI_STACK_MAX                    512
#define SI_FRAMES_MAX                   64
#define SI_VARS_MAX                     256
#define SI_FUNCTIONS_MAX                128
#define SI_NATIVES_MAX                  256
#define SI_NATIVE_NAME_MAX              64
#define SI_CONSTANTS_MAX                4096
#define SI_CODE_MAX                     65536
#define SI_STR_ARENA_MAX                65536
#define SI_MAX_INSTRUCTIONS_PER_FRAME   10000

/* Pre-allocated VM pools for Arrays, Structs, and temporary Strings */
#define SI_MAX_ARRAYS                   32
#define SI_MAX_ARRAY_LEN                64
#define SI_MAX_STRUCT_DEFS              32
#define SI_MAX_STRUCT_FIELDS            16
#define SI_MAX_CLASS_METHODS            48
#define SI_MAX_STRUCTS                  256
#define SI_TEMP_STR_SLOTS               32
#define SI_TEMP_STR_LEN                 256

/* Binary .sic bytecode format header */
#define SI_BYTECODE_MAGIC               0x4349532EU /* ".SIC" in little-endian */
#define SI_BYTECODE_VERSION             4U

/* ============================================================================
 * Inline Composite Types and Generational Handles (zero malloc at runtime)
 * ============================================================================ */
typedef struct {
    alignas(16) float x;
    float y;
} SiVec2;

typedef struct {
    alignas(16) float x;
    float y;
    float z;
} SiVec3; /* sizeof(SiVec3) == 16 due to alignas(16) for aligned 128-bit SIMD loads */

typedef struct {
    alignas(16) float x;
    float y;
    float z;
    float w;
} SiQuat;

typedef struct {
    alignas(16) float r;
    float g;
    float b;
    float a;
} SiColor;

/* Generational Handle: upper 16 bits = generation, lower 16 bits = index+1 (0 = invalid) */
typedef uint32_t SiHandle;
#define SI_HANDLE_NULL ((SiHandle)0U)

/* ============================================================================
 * Static Type System and Tagged Union (inline on the VM stack)
 * ============================================================================ */
typedef enum : uint8_t {
    SI_TYPE_VOID = 0,
    SI_TYPE_INT,
    SI_TYPE_FLOAT,
    SI_TYPE_BOOL,
    SI_TYPE_STR,
    SI_TYPE_VEC2,
    SI_TYPE_VEC3,
    SI_TYPE_QUAT,
    SI_TYPE_COLOR,
    SI_TYPE_ENTITY,
    SI_TYPE_CLIP,
    SI_TYPE_SCENE,
    SI_TYPE_ARRAY,
    SI_TYPE_STRUCT,
    SI_TYPE_ANY /* Used at compile time for custom/variadic native functions */
} SiType;

typedef struct {
    SiType type;
    union {
        int64_t     i;
        double      f;
        bool        b;
        const char* s;
        SiVec2      v2;
        SiVec3      v3;
        SiQuat      q;
        SiColor     c;
        SiHandle    handle;
        int32_t     arr_id;
        int32_t     struct_id;
    } as;
} SiValue;

static inline SiValue si_val_void(void) {
    SiValue v;
    v.type = SI_TYPE_VOID;
    v.as.i = 0;
    return v;
}

static inline SiValue si_val_int(int64_t val) {
    SiValue v;
    v.type = SI_TYPE_INT;
    v.as.i = val;
    return v;
}

static inline SiValue si_val_float(double val) {
    SiValue v;
    v.type = SI_TYPE_FLOAT;
    v.as.f = val;
    return v;
}

static inline SiValue si_val_bool(bool val) {
    SiValue v;
    v.type = SI_TYPE_BOOL;
    v.as.b = val;
    return v;
}

static inline SiValue si_val_str(const char* val) {
    SiValue v;
    v.type = SI_TYPE_STR;
    v.as.s = val;
    return v;
}

static inline SiValue si_val_vec2(float x, float y) {
    SiValue v;
    v.type = SI_TYPE_VEC2;
    v.as.v2.x = x;
    v.as.v2.y = y;
    return v;
}

static inline SiValue si_val_vec3(float x, float y, float z) {
    SiValue v;
    v.type = SI_TYPE_VEC3;
    v.as.v3.x = x;
    v.as.v3.y = y;
    v.as.v3.z = z;
    return v;
}

static inline SiValue si_val_quat(float x, float y, float z, float w) {
    SiValue v;
    v.type = SI_TYPE_QUAT;
    v.as.q.x = x;
    v.as.q.y = y;
    v.as.q.z = z;
    v.as.q.w = w;
    return v;
}

static inline SiValue si_val_color(float r, float g, float b, float a) {
    SiValue v;
    v.type = SI_TYPE_COLOR;
    v.as.c.r = r;
    v.as.c.g = g;
    v.as.c.b = b;
    v.as.c.a = a;
    return v;
}

static inline SiValue si_val_entity(SiHandle handle) {
    SiValue v;
    v.type = SI_TYPE_ENTITY;
    v.as.handle = handle;
    return v;
}

static inline SiValue si_val_clip(SiHandle handle) {
    SiValue v;
    v.type = SI_TYPE_CLIP;
    v.as.handle = handle;
    return v;
}

static inline SiValue si_val_scene(SiHandle handle) {
    SiValue v;
    v.type = SI_TYPE_SCENE;
    v.as.handle = handle;
    return v;
}

static inline SiValue si_val_array(int32_t arr_id) {
    SiValue v;
    v.type = SI_TYPE_ARRAY;
    v.as.arr_id = arr_id;
    return v;
}

static inline SiValue si_val_struct(int32_t struct_id) {
    SiValue v;
    v.type = SI_TYPE_STRUCT;
    v.as.struct_id = struct_id;
    return v;
}

static inline const char* si_type_name(SiType type) {
    switch (type) {
        case SI_TYPE_VOID:   return "void";
        case SI_TYPE_INT:    return "int";
        case SI_TYPE_FLOAT:  return "float";
        case SI_TYPE_BOOL:   return "bool";
        case SI_TYPE_STR:    return "str";
        case SI_TYPE_VEC2:   return "vec2";
        case SI_TYPE_VEC3:   return "vec3";
        case SI_TYPE_QUAT:   return "quat";
        case SI_TYPE_COLOR:  return "color";
        case SI_TYPE_ENTITY: return "entity";
        case SI_TYPE_CLIP:   return "clip";
        case SI_TYPE_SCENE:  return "scene";
        case SI_TYPE_ARRAY:  return "array";
        case SI_TYPE_STRUCT: return "struct";
        case SI_TYPE_ANY:    return "any";
        default:             return "unknown";
    }
}

/* ============================================================================
 * Stack-Based Virtual Machine Instruction Set (OpCodes)
 * ============================================================================ */
typedef enum : uint8_t {
    OP_CONST = 0,         /* [u16 const_idx] Push constant                             */
    OP_TRUE,              /* Push boolean true                                         */
    OP_FALSE,             /* Push boolean false                                        */
    OP_POP,               /* Discard top of stack                                      */
    OP_DUP,               /* Duplicate top stack value (used by class constructors)    */
    OP_DUP2,              /* Duplicate top 2 stack values (used by arr[i] += expr)     */

    OP_GET_LOCAL,         /* [u8 slot] Push stack[frame->base_sp + slot]               */
    OP_SET_LOCAL,         /* [u8 slot] Store top into stack[frame->base_sp + slot]     */
    OP_GET_GLOBAL,        /* [u8 slot] Push root-scope variable stack[slot]            */
    OP_SET_GLOBAL,        /* [u8 slot] Store top into root-scope variable              */

    OP_GET_FIELD,         /* [u8 field_idx] Read vec/color component or struct field   */
    OP_SET_FIELD,         /* [u8 slot] [u8 field_idx] Write field of local variable    */
    OP_SET_GLOBAL_FIELD,  /* [u8 slot] [u8 field_idx] Write field of global variable   */

    OP_ADD,               /* a + b (int/float/vec2/vec3/str concat)                    */
    OP_SUB,               /* a - b (int/float/vec2/vec3)                               */
    OP_MUL,               /* a * b (int/float)                                         */
    OP_DIV,               /* a / b (int/float)                                         */
    OP_NEGATE,            /* -a    (int/float)                                         */
    OP_NOT,               /* !a    (bool)                                              */

    OP_EQUAL,             /* a == b                                                    */
    OP_NOT_EQUAL,         /* a != b                                                    */
    OP_LESS,              /* a < b                                                     */
    OP_LESS_EQUAL,        /* a <= b                                                    */
    OP_GREATER,           /* a > b                                                     */
    OP_GREATER_EQUAL,     /* a >= b                                                    */

    OP_JUMP,              /* [u16 offset] Unconditional forward jump                   */
    OP_JUMP_IF_FALSE,     /* [u16 offset] Pop condition; jump if false                 */
    OP_LOOP,              /* [u16 offset] Backward jump (while/for loops)              */

    OP_CALL,              /* [u8 func_idx] [u8 arg_count] Call internal fn O(1)        */
    OP_CALL_VIRTUAL,      /* [u8 method_slot] [u8 arg_count] Polymorphic vtable call   */
    OP_RETURN,            /* Return top of stack to previous CallFrame                 */
    OP_CALL_NATIVE,       /* [u8 native_slot] [u8 arg_count] Call C native fn O(1)     */

    OP_NEW_ARRAY,         /* [u8 size] Allocate fixed array in VM pool                 */
    OP_GET_INDEX,         /* Pop idx and arr; push arr[idx]                            */
    OP_SET_INDEX,         /* Pop val, idx, arr; store arr[idx]=val; push val           */

    OP_NEW_STRUCT,        /* [u8 struct_def_idx] Instantiate struct in VM pool         */

    OP_HALT               /* Terminate script execution                                */
} SiOpCode;

/* C23 compile-time ABI & 128-bit SIMD alignment guarantees */
static_assert(sizeof(SiVec3) == 16);
static_assert(alignof(SiVec3) == 16);
static_assert(sizeof(SiQuat) == 16);
static_assert(sizeof(SiColor) == 16);
static_assert(sizeof(SiType) == 1);
static_assert(sizeof(SiOpCode) == 1);
static_assert(OP_HALT < 256);

/* ============================================================================
 * Internal Function (fn) and Custom Struct Metadata in SiChunk
 * ============================================================================ */
typedef struct {
    char     name[64];
    uint32_t entry_ip;
    uint8_t  arity;
    uint8_t  return_type;
} SiFunctionEntry;

typedef struct {
    char     name[64];
    char     fields[SI_MAX_STRUCT_FIELDS][32];
    uint8_t  field_types[SI_MAX_STRUCT_FIELDS];
    int16_t  field_struct_types[SI_MAX_STRUCT_FIELDS];
    uint32_t field_count;

    /* OOP metadata: single inheritance, constructor, and O(1) static vtable */
    bool     is_abstract;                             /* true for 'abstract class' */
    int16_t  parent_struct;                           /* -1 if no base class */
    int16_t  init_func_idx;                           /* -1 if no fn init()  */
    char     method_names[SI_MAX_CLASS_METHODS][32];
    int16_t  vtable[SI_MAX_CLASS_METHODS];            /* slot -> func_idx    */
    uint32_t method_count;
} SiStructDef;

/* ============================================================================
 * Bytecode Chunk Structure (in-memory .sic representation)
 * ============================================================================ */
typedef struct {
    uint8_t*        code;
    uint32_t*       lines;
    uint32_t        code_count;
    uint32_t        code_capacity;

    SiValue*        constants;
    uint32_t        const_count;
    uint32_t        const_capacity;

    /* Contiguous arena for all string literals (zero per-string malloc) */
    char*           str_arena;
    uint32_t        str_arena_used;
    uint32_t        str_arena_capacity;

    /* Table of native function names referenced by the bytecode */
    char            native_names[SI_NATIVES_MAX][SI_NATIVE_NAME_MAX];
    uint32_t        native_count;

    /* Tables of internal functions (fn) and structs declared in the script */
    SiFunctionEntry functions[SI_FUNCTIONS_MAX];
    uint32_t        function_count;

    SiStructDef     structs[SI_MAX_STRUCT_DEFS];
    uint32_t        struct_count;

    /* Total variable slots used by the script */
    uint32_t        var_count;
} SiChunk;

#endif /* SI_COMMON_H */
