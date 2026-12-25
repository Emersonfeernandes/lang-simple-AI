#include "si_compiler.h"
#include "si_lexer.h"
#include "si_stdlib.h"

#include <stdckdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * SiChunk Management (Bytecode, Constants, String Arena)
 * ============================================================================ */

void si_chunk_init(SiChunk* chunk) {
    memset(chunk, 0, sizeof(SiChunk));
}

void si_chunk_free(SiChunk* chunk) {
    free(chunk->code);
    free(chunk->lines);
    free(chunk->constants);
    free(chunk->str_arena);
    memset(chunk, 0, sizeof(SiChunk));
}

static bool chunk_ensure_code(SiChunk* chunk, uint32_t extra) {
    uint32_t required = 0;
    if (ckd_add(&required, chunk->code_count, extra) || required > SI_CODE_MAX) {
        return false;
    }
    if (required > chunk->code_capacity) {
        uint32_t new_cap = chunk->code_capacity < 256 ? 256 : chunk->code_capacity * 2;
        while (new_cap < required) new_cap *= 2;
        if (new_cap > SI_CODE_MAX) new_cap = SI_CODE_MAX;

        size_t code_bytes = 0, lines_bytes = 0;
        if (ckd_mul(&code_bytes, (size_t)new_cap, sizeof(uint8_t)) ||
            ckd_mul(&lines_bytes, (size_t)new_cap, sizeof(uint32_t))) {
            return false;
        }
        uint8_t* new_code = (uint8_t*)realloc(chunk->code, code_bytes);
        uint32_t* new_lines = (uint32_t*)realloc(chunk->lines, lines_bytes);
        if (!new_code || !new_lines) {
            if (new_code) chunk->code = new_code;
            if (new_lines) chunk->lines = new_lines;
            return false;
        }
        chunk->code = new_code;
        chunk->lines = new_lines;
        chunk->code_capacity = new_cap;
    }
    return true;
}

static bool chunk_write_byte(SiChunk* chunk, uint8_t byte, uint32_t line) {
    if (!chunk_ensure_code(chunk, 1)) return false;
    chunk->code[chunk->code_count] = byte;
    chunk->lines[chunk->code_count] = line;
    chunk->code_count++;
    return true;
}

static int32_t chunk_add_constant(SiChunk* chunk, SiValue value) {
    /* Deduplicate scalar and string constants to keep .sic files compact */
    for (uint32_t i = 0; i < chunk->const_count; i++) {
        const SiValue* c = &chunk->constants[i];
        if (c->type != value.type) continue;
        if (c->type == SI_TYPE_INT && c->as.i == value.as.i) {
            return (int32_t)i;
        }
        if (c->type == SI_TYPE_FLOAT &&
            memcmp(&c->as.f, &value.as.f, sizeof(double)) == 0) {
            return (int32_t)i;
        }
        if (c->type == SI_TYPE_BOOL && c->as.b == value.as.b) {
            return (int32_t)i;
        }
        if (c->type == SI_TYPE_STR && c->as.s && value.as.s &&
            strcmp(c->as.s, value.as.s) == 0) {
            return (int32_t)i;
        }
    }

    if (chunk->const_count >= SI_CONSTANTS_MAX) {
        return -1;
    }
    if (chunk->const_count >= chunk->const_capacity) {
        uint32_t new_cap = chunk->const_capacity < 64 ? 64 : chunk->const_capacity * 2;
        if (new_cap > SI_CONSTANTS_MAX) new_cap = SI_CONSTANTS_MAX;

        size_t const_bytes = 0;
        if (ckd_mul(&const_bytes, (size_t)new_cap, sizeof(SiValue))) return -1;
        SiValue* new_consts = (SiValue*)realloc(chunk->constants, const_bytes);
        if (!new_consts) return -1;
        chunk->constants = new_consts;
        chunk->const_capacity = new_cap;
    }
    chunk->constants[chunk->const_count] = value;
    return (int32_t)(chunk->const_count++);
}

static int32_t chunk_intern_string(SiChunk* chunk, const char* raw, uint32_t raw_len) {
    uint32_t needed = raw_len + 1;
    if (chunk->str_arena_used + needed > SI_STR_ARENA_MAX) {
        return -1;
    }
    if (chunk->str_arena_used + needed > chunk->str_arena_capacity) {
        uint32_t new_cap = chunk->str_arena_capacity < 512 ? 512 : chunk->str_arena_capacity * 2;
        while (new_cap < chunk->str_arena_used + needed) new_cap *= 2;
        if (new_cap > SI_STR_ARENA_MAX) new_cap = SI_STR_ARENA_MAX;

        size_t str_offsets[SI_CONSTANTS_MAX];
        for (uint32_t i = 0; i < chunk->const_count; i++) {
            if (chunk->constants[i].type == SI_TYPE_STR && chunk->constants[i].as.s != nullptr) {
                str_offsets[i] = (size_t)(chunk->constants[i].as.s - chunk->str_arena);
            }
        }

        char* new_arena = (char*)realloc(chunk->str_arena, new_cap);
        if (!new_arena) return -1;

        for (uint32_t i = 0; i < chunk->const_count; i++) {
            if (chunk->constants[i].type == SI_TYPE_STR && chunk->constants[i].as.s != nullptr) {
                chunk->constants[i].as.s = new_arena + str_offsets[i];
            }
        }
        chunk->str_arena = new_arena;
        chunk->str_arena_capacity = new_cap;
    }

    uint32_t offset = chunk->str_arena_used;
    char* dst = chunk->str_arena + offset;
    uint32_t out_len = 0;

    for (uint32_t i = 0; i < raw_len; i++) {
        if (raw[i] == '\\' && i + 1 < raw_len) {
            i++;
            switch (raw[i]) {
                case 'n':  dst[out_len++] = '\n'; break;
                case 't':  dst[out_len++] = '\t'; break;
                case 'r':  dst[out_len++] = '\r'; break;
                case '"':  dst[out_len++] = '"';  break;
                case '\\': dst[out_len++] = '\\'; break;
                default:   dst[out_len++] = raw[i]; break;
            }
        } else {
            dst[out_len++] = raw[i];
        }
    }
    dst[out_len++] = '\0';
    chunk->str_arena_used += out_len;

    return (int32_t)offset;
}

static int32_t chunk_add_native_name(SiChunk* chunk, const char* name, uint32_t len) {
    if (len >= SI_NATIVE_NAME_MAX) return -1;

    for (uint32_t i = 0; i < chunk->native_count; i++) {
        if (strlen(chunk->native_names[i]) == len &&
            memcmp(chunk->native_names[i], name, len) == 0) {
            return (int32_t)i;
        }
    }

    if (chunk->native_count >= SI_NATIVES_MAX) return -1;

    uint32_t idx = chunk->native_count++;
    memcpy(chunk->native_names[idx], name, len);
    chunk->native_names[idx][len] = '\0';
    return (int32_t)idx;
}

/* ============================================================================
 * Recursive Descent Parser v0.2
 * Supports: fn/return, struct, fixed arrays, .x/.r fields, for/break/continue,
 * compound assignment, string concatenation, and stack-allocated locals (Call Stack).
 * ============================================================================ */

#define SI_MAX_LOOP_DEPTH    16
#define SI_MAX_LOOP_BREAKS   32
#define SI_MAX_IMPORT_DEPTH  16
#define SI_MAX_IMPORTS       64
#define SI_MAX_IMPORT_NAMES  16

typedef enum {
    SI_IMPORT_ALL = 0,
    SI_IMPORT_STRUCTS_ONLY,
    SI_IMPORT_FNS_ONLY,
    SI_IMPORT_NAMED
} SiImportMode;

typedef struct {
    char         path[512];
    SiImportMode mode;
} SiImportRecord;

typedef struct {
    SiType type;
    int    struct_idx;  /* >= 0 if type == SI_TYPE_STRUCT or array of structs */
    SiType elem_type;   /* element type if type == SI_TYPE_ARRAY              */
} SiExprType;

typedef struct {
    char       name[64];
    uint32_t   name_len;
    SiExprType info;
    int        scope_depth;
} SiLocal;

typedef struct {
    uint32_t continue_target;
    int      scope_depth;
    uint32_t break_jumps[SI_MAX_LOOP_BREAKS];
    int      break_count;
} SiLoopContext;

typedef struct {
    SiLexer       lexer;
    SiToken       current;
    SiToken       previous;
    SiChunk*      chunk;

    /* Local variable stack for the current frame (slots 0..local_count-1) */
    SiLocal       locals[SI_VARS_MAX];
    uint32_t      local_count;

    /* Snapshot of root-scope variables (accessible inside 'fn' via OP_GET_GLOBAL) */
    SiLocal       globals[SI_VARS_MAX];
    uint32_t      global_count;

    int           scope_depth;
    int           function_depth;
    SiType        current_fn_return;

    SiLoopContext loops[SI_MAX_LOOP_DEPTH];
    int           loop_depth;

    /* Module import state ('use') */
    char           current_dir[512];
    SiImportRecord imports[SI_MAX_IMPORTS];
    uint32_t       import_count;
    int            import_depth;

    bool          had_error;
    bool          panic_mode;
} SiParser;

static inline SiExprType expr_type(SiType t) {
    SiExprType e = { t, -1, SI_TYPE_VOID };
    return e;
}

static inline SiExprType expr_struct(int struct_idx) {
    SiExprType e = { SI_TYPE_STRUCT, struct_idx, SI_TYPE_VOID };
    return e;
}

static inline SiExprType expr_array(SiType elem_type, int elem_struct_idx) {
    SiExprType e = { SI_TYPE_ARRAY, elem_struct_idx, elem_type };
    return e;
}

static void error_at(SiParser* p, const SiToken* token, const char* message) {
    if (p->panic_mode) return;
    p->panic_mode = true;
    p->had_error = true;

    fprintf(stderr, "[Erro Linha %u]", token->line);
    if (token->type == TOKEN_EOF) {
        fprintf(stderr, " no fim do arquivo");
    } else if (token->type != TOKEN_ERROR) {
        fprintf(stderr, " em '%.*s'", (int)token->length, token->start);
    }
    fprintf(stderr, ": %s\n", message);
}

static void error_current(SiParser* p, const char* message) {
    error_at(p, &p->current, message);
}

static void error_previous(SiParser* p, const char* message) {
    error_at(p, &p->previous, message);
}

static void advance_token(SiParser* p) {
    p->previous = p->current;
    for (;;) {
        p->current = si_lexer_next_token(&p->lexer);
        if (p->current.type != TOKEN_ERROR) break;
        error_current(p, p->current.start);
    }
}

static bool check(const SiParser* p, SiTokenType type) {
    return p->current.type == type;
}

static bool match_token(SiParser* p, SiTokenType type) {
    if (!check(p, type)) return false;
    advance_token(p);
    return true;
}

static void consume(SiParser* p, SiTokenType type, const char* message) {
    if (p->current.type == type) {
        advance_token(p);
        return;
    }
    error_current(p, message);
}

static void synchronize(SiParser* p) {
    p->panic_mode = false;
    while (p->current.type != TOKEN_EOF) {
        if (p->previous.type == TOKEN_RBRACE || p->previous.type == TOKEN_SEMICOLON) {
            return;
        }
        switch (p->current.type) {
            case TOKEN_KW_INT:
            case TOKEN_KW_FLOAT:
            case TOKEN_KW_BOOL:
            case TOKEN_KW_STR:
            case TOKEN_KW_VEC2:
            case TOKEN_KW_VEC3:
            case TOKEN_KW_QUAT:
            case TOKEN_KW_COLOR:
            case TOKEN_KW_ENTITY:
            case TOKEN_KW_CLIP:
            case TOKEN_KW_SCENE:
            case TOKEN_KW_IF:
            case TOKEN_KW_WHILE:
            case TOKEN_KW_FOR:
            case TOKEN_KW_FN:
            case TOKEN_KW_STRUCT:
            case TOKEN_KW_USE:
            case TOKEN_KW_RETURN:
            case TOKEN_KW_BREAK:
            case TOKEN_KW_CONTINUE:
            case TOKEN_RBRACE:
                return;
            default:
                break;
        }
        advance_token(p);
    }
}

/* Bytecode Emission */
static void emit_byte(SiParser* p, uint8_t byte) {
    if (!chunk_write_byte(p->chunk, byte, p->previous.line)) {
        error_previous(p, "Limite maximo de bytecode excedido.");
    }
}

static void emit_u16(SiParser* p, uint16_t val) {
    emit_byte(p, (uint8_t)((val >> 8) & 0xFF));
    emit_byte(p, (uint8_t)(val & 0xFF));
}

static void emit_constant(SiParser* p, SiValue value) {
    int32_t idx = chunk_add_constant(p->chunk, value);
    if (idx < 0) {
        error_previous(p, "Limite maximo de constantes excedido.");
        return;
    }
    emit_byte(p, OP_CONST);
    emit_u16(p, (uint16_t)idx);
}

static uint32_t emit_jump(SiParser* p, uint8_t opcode) {
    emit_byte(p, opcode);
    emit_byte(p, 0xFF);
    emit_byte(p, 0xFF);
    return p->chunk->code_count - 2;
}

static void patch_jump(SiParser* p, uint32_t offset_pos) {
    uint32_t jump = p->chunk->code_count - offset_pos - 2;
    if (jump > UINT16_MAX) {
        error_previous(p, "Salto de bytecode excede o limite de 65535 bytes.");
        return;
    }
    p->chunk->code[offset_pos]     = (uint8_t)((jump >> 8) & 0xFF);
    p->chunk->code[offset_pos + 1] = (uint8_t)(jump & 0xFF);
}

static void emit_loop(SiParser* p, uint32_t loop_start) {
    emit_byte(p, OP_LOOP);
    uint32_t offset = p->chunk->code_count - loop_start + 2;
    if (offset > UINT16_MAX) {
        error_previous(p, "Corpo do loop excede o limite de 65535 bytes.");
        return;
    }
    emit_u16(p, (uint16_t)offset);
}

/* Symbol Lookups for Structs, Functions, and Variables */
static int find_struct_def(const SiChunk* chunk, const char* name, uint32_t len) {
    for (uint32_t i = 0; i < chunk->struct_count; i++) {
        if (strlen(chunk->structs[i].name) == len &&
            memcmp(chunk->structs[i].name, name, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int find_struct_field(const SiStructDef* def, const char* name, uint32_t len) {
    for (uint32_t i = 0; i < def->field_count; i++) {
        if (strlen(def->fields[i]) == len &&
            memcmp(def->fields[i], name, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int find_class_method(const SiStructDef* def, const char* name, uint32_t len) {
    for (uint32_t i = 0; i < def->method_count; i++) {
        if (strlen(def->method_names[i]) == len &&
            memcmp(def->method_names[i], name, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static bool is_struct_assignable(const SiChunk* chunk, int target_st, int value_st) {
    if (target_st < 0 || value_st < 0) return true;
    int cur = value_st;
    int guard = 0;
    while (cur >= 0 && cur < (int)chunk->struct_count && guard++ < SI_MAX_STRUCT_DEFS) {
        if (cur == target_st) return true;
        cur = chunk->structs[cur].parent_struct;
    }
    return false;
}

static int find_function(const SiChunk* chunk, const char* name, uint32_t len) {
    for (uint32_t i = 0; i < chunk->function_count; i++) {
        if (strlen(chunk->functions[i].name) == len &&
            memcmp(chunk->functions[i].name, name, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int resolve_local(const SiParser* p, const char* name, uint32_t len) {
    for (int i = (int)p->local_count - 1; i >= 0; i--) {
        if (p->locals[i].name_len == len &&
            memcmp(p->locals[i].name, name, len) == 0) {
            return i;
        }
    }
    return -1;
}

static int resolve_global(const SiParser* p, const char* name, uint32_t len) {
    for (int i = (int)p->global_count - 1; i >= 0; i--) {
        if (p->globals[i].name_len == len &&
            memcmp(p->globals[i].name, name, len) == 0) {
            return i;
        }
    }
    return -1;
}

static int declare_local(SiParser* p, const SiToken* name_tok, SiExprType info) {
    if (name_tok->length >= sizeof(p->locals[0].name)) {
        error_at(p, name_tok, "Nome de variavel muito longo (maximo 63 caracteres).");
        return -1;
    }

    for (int i = (int)p->local_count - 1; i >= 0; i--) {
        if (p->locals[i].scope_depth == p->scope_depth &&
            p->locals[i].name_len == name_tok->length &&
            memcmp(p->locals[i].name, name_tok->start, name_tok->length) == 0) {
            error_at(p, name_tok, "Variavel ja declarada neste escopo.");
            return -1;
        }
    }

    if (p->local_count >= SI_VARS_MAX) {
        error_at(p, name_tok, "Limite maximo de variaveis (256) excedido.");
        return -1;
    }

    int slot = (int)p->local_count;
    SiLocal* loc = &p->locals[p->local_count++];
    memcpy(loc->name, name_tok->start, name_tok->length);
    loc->name[name_tok->length] = '\0';
    loc->name_len = name_tok->length;
    loc->info = info;
    loc->scope_depth = p->scope_depth;

    if (p->local_count > p->chunk->var_count) {
        p->chunk->var_count = p->local_count;
    }
    return slot;
}

static void begin_scope(SiParser* p) {
    p->scope_depth++;
}

static void end_scope(SiParser* p) {
    p->scope_depth--;
    while (p->local_count > 0 && p->locals[p->local_count - 1].scope_depth > p->scope_depth) {
        p->local_count--;
        emit_byte(p, OP_POP);
    }
}

static bool is_numeric(SiType t) {
    return t == SI_TYPE_INT || t == SI_TYPE_FLOAT || t == SI_TYPE_ANY;
}

static bool types_assignable(SiType target, SiType source) {
    if (target == SI_TYPE_ANY || source == SI_TYPE_ANY) return true;
    if (target == source) return true;
    if (target == SI_TYPE_FLOAT && source == SI_TYPE_INT) return true;
    return false;
}

static bool match_builtin_type(SiParser* p, SiType* out_type) {
    if (match_token(p, TOKEN_KW_INT))    { *out_type = SI_TYPE_INT;    return true; }
    if (match_token(p, TOKEN_KW_FLOAT))  { *out_type = SI_TYPE_FLOAT;  return true; }
    if (match_token(p, TOKEN_KW_BOOL))   { *out_type = SI_TYPE_BOOL;   return true; }
    if (match_token(p, TOKEN_KW_STR))    { *out_type = SI_TYPE_STR;    return true; }
    if (match_token(p, TOKEN_KW_VEC2))   { *out_type = SI_TYPE_VEC2;   return true; }
    if (match_token(p, TOKEN_KW_VEC3))   { *out_type = SI_TYPE_VEC3;   return true; }
    if (match_token(p, TOKEN_KW_QUAT))   { *out_type = SI_TYPE_QUAT;   return true; }
    if (match_token(p, TOKEN_KW_COLOR))  { *out_type = SI_TYPE_COLOR;  return true; }
    if (match_token(p, TOKEN_KW_ENTITY)) { *out_type = SI_TYPE_ENTITY; return true; }
    if (match_token(p, TOKEN_KW_CLIP))   { *out_type = SI_TYPE_CLIP;   return true; }
    if (match_token(p, TOKEN_KW_SCENE))  { *out_type = SI_TYPE_SCENE;  return true; }
    return false;
}

static bool match_compound_assign(SiParser* p, uint8_t* out_op) {
    if (match_token(p, TOKEN_PLUS_EQUAL))  { *out_op = OP_ADD; return true; }
    if (match_token(p, TOKEN_MINUS_EQUAL)) { *out_op = OP_SUB; return true; }
    if (match_token(p, TOKEN_STAR_EQUAL))  { *out_op = OP_MUL; return true; }
    if (match_token(p, TOKEN_SLASH_EQUAL)) { *out_op = OP_DIV; return true; }
    return false;
}

static bool match_inc_dec(SiParser* p, uint8_t* out_op) {
    if (!p->current.preceded_by_newline && match_token(p, TOKEN_PLUS_PLUS)) {
        *out_op = OP_ADD;
        return true;
    }
    if (!p->current.preceded_by_newline && match_token(p, TOKEN_MINUS_MINUS)) {
        *out_op = OP_SUB;
        return true;
    }
    return false;
}

static void emit_one_for_type(SiParser* p, SiType t) {
    if (t == SI_TYPE_FLOAT) {
        emit_constant(p, si_val_float(1.0));
    } else {
        emit_constant(p, si_val_int(1));
    }
}

/* Maps vec2/vec3/quat/color field names to O(1) indices */
static int parse_vec_field_index(SiParser* p, SiType target_type) {
    consume(p, TOKEN_IDENTIFIER, "Esperado nome do campo apos '.' (x, y, z, w ou r, g, b, a).");
    if (p->previous.length == 1) {
        char c = p->previous.start[0];
        int idx = -1;
        if (c == 'x' || c == 'r') idx = 0;
        else if (c == 'y' || c == 'g') idx = 1;
        else if (c == 'z' || c == 'b') idx = 2;
        else if (c == 'w' || c == 'a') idx = 3;

        if (idx >= 0) {
            if (target_type == SI_TYPE_VEC2 && idx > 1) {
                error_previous(p, "Campo invalido para vec2 (use .x ou .y).");
                return -1;
            }
            if (target_type == SI_TYPE_VEC3 && idx > 2) {
                error_previous(p, "Campo invalido para vec3 (use .x, .y ou .z).");
                return -1;
            }
            return idx;
        }
    }
    error_previous(p, "Campo invalido. Use x, y, z, w ou r, g, b, a.");
    return -1;
}

/* Forward declarations */
static SiExprType parse_expression(SiParser* p);
static void       parse_statement(SiParser* p);
static void       parse_declaration(SiParser* p);
static void       parse_block(SiParser* p);

/* ============================================================================
 * Expression Rules (Precedence, Fields, Indexing, and Calls)
 * ============================================================================ */

static SiExprType parse_call(SiParser* p, SiToken name_tok) {
    /* '(' has already been consumed */
    /* 1. Struct / Class constructor: StructName() or ClassName(args...) */
    int st_idx = find_struct_def(p->chunk, name_tok.start, name_tok.length);
    if (st_idx >= 0) {
        SiStructDef* def = &p->chunk->structs[st_idx];
        if (def->is_abstract) {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "Classe abstrata '%s' nao pode ser instanciada diretamente; deve ser herdada.",
                     def->name);
            error_at(p, &name_tok, msg);
            return expr_struct(st_idx);
        }
        if (def->init_func_idx >= 0) {
            SiFunctionEntry* init_fn = &p->chunk->functions[def->init_func_idx];
            emit_byte(p, OP_NEW_STRUCT);
            emit_byte(p, (uint8_t)st_idx);
            emit_byte(p, OP_DUP);

            uint8_t init_args = 0;
            if (!check(p, TOKEN_RPAREN)) {
                do {
                    if (init_args >= 15) {
                        error_current(p, "Maximo de 15 argumentos em construtor init.");
                        break;
                    }
                    parse_expression(p);
                    init_args++;
                } while (match_token(p, TOKEN_COMMA));
            }
            consume(p, TOKEN_RPAREN, "Esperado ')' apos argumentos do construtor.");

            if ((uint8_t)(1 + init_args) != init_fn->arity) {
                char msg[128];
                snprintf(msg, sizeof(msg),
                         "Construtor '%s.init' espera %u argumento(s), mas recebeu %u.",
                         def->name, (unsigned)(init_fn->arity - 1), init_args);
                error_at(p, &name_tok, msg);
            }

            emit_byte(p, OP_CALL);
            emit_byte(p, (uint8_t)def->init_func_idx);
            emit_byte(p, (uint8_t)(1 + init_args));
            emit_byte(p, OP_POP); /* Discard void return; initialized object stays on stack */
            return expr_struct(st_idx);
        }

        consume(p, TOKEN_RPAREN, "Construtor de struct sem 'fn init' nao recebe argumentos; use '()'.");
        emit_byte(p, OP_NEW_STRUCT);
        emit_byte(p, (uint8_t)st_idx);
        return expr_struct(st_idx);
    }

    /* 2. Parse arguments */
    uint8_t arg_count = 0;
    SiExprType arg_types[16];

    if (!check(p, TOKEN_RPAREN)) {
        do {
            if (arg_count >= 16) {
                error_current(p, "Maximo de 16 argumentos em chamada de funcao.");
                break;
            }
            arg_types[arg_count] = parse_expression(p);
            arg_count++;
        } while (match_token(p, TOKEN_COMMA));
    }

    consume(p, TOKEN_RPAREN, "Esperado ')' apos argumentos da funcao.");

    /* 3. Internal function defined in the script (fn) */
    int func_idx = find_function(p->chunk, name_tok.start, name_tok.length);
    if (func_idx >= 0) {
        SiFunctionEntry* fn = &p->chunk->functions[func_idx];
        if (arg_count != fn->arity) {
            char msg[128];
            snprintf(msg, sizeof(msg),
                     "Funcao '%s' espera %u argumento(s), mas recebeu %u.",
                     fn->name, fn->arity, arg_count);
            error_at(p, &name_tok, msg);
        }
        emit_byte(p, OP_CALL);
        emit_byte(p, (uint8_t)func_idx);
        emit_byte(p, arg_count);
        return expr_type((SiType)fn->return_type);
    }

    /* 4. Native C function (Runtime API or custom) */
    const SiNativeSig* sig = si_stdlib_lookup_sig(name_tok.start, name_tok.length);
    SiType return_type = SI_TYPE_ANY;

    if (sig != nullptr) {
        return_type = sig->return_type;
        if (sig->param_count >= 0) {
            if ((int)arg_count != sig->param_count) {
                char msg[128];
                snprintf(msg, sizeof(msg),
                         "Funcao '%s' espera %d argumento(s), mas recebeu %u.",
                         sig->name, sig->param_count, arg_count);
                error_at(p, &name_tok, msg);
            } else {
                for (int i = 0; i < sig->param_count; i++) {
                    if (!p->had_error && !types_assignable(sig->params[i], arg_types[i].type)) {
                        char msg[160];
                        snprintf(msg, sizeof(msg),
                                 "Argumento %d de '%s' incompativel: esperado '%s', obtido '%s'.",
                                 i + 1, sig->name,
                                 si_type_name(sig->params[i]),
                                 si_type_name(arg_types[i].type));
                        error_at(p, &name_tok, msg);
                        break;
                    }
                }
            }
        }
    }

    int32_t native_idx = chunk_add_native_name(p->chunk, name_tok.start, name_tok.length);
    if (native_idx < 0) {
        error_at(p, &name_tok, "Limite de funcoes nativas ou tamanho do nome excedido.");
        return expr_type(SI_TYPE_VOID);
    }

    emit_byte(p, OP_CALL_NATIVE);
    emit_byte(p, (uint8_t)native_idx);
    emit_byte(p, arg_count);

    return expr_type(return_type);
}

static SiExprType parse_primary(SiParser* p) {
    if (match_token(p, TOKEN_INT_LIT)) {
        char buf[64];
        uint32_t len = p->previous.length < 63 ? p->previous.length : 63;
        memcpy(buf, p->previous.start, len);
        buf[len] = '\0';
        int64_t val = strtoll(buf, nullptr, 10);
        emit_constant(p, si_val_int(val));
        return expr_type(SI_TYPE_INT);
    }

    if (match_token(p, TOKEN_FLOAT_LIT)) {
        char buf[64];
        uint32_t len = p->previous.length < 63 ? p->previous.length : 63;
        memcpy(buf, p->previous.start, len);
        buf[len] = '\0';
        double val = strtod(buf, nullptr);
        emit_constant(p, si_val_float(val));
        return expr_type(SI_TYPE_FLOAT);
    }

    if (match_token(p, TOKEN_STRING_LIT)) {
        const char* raw = p->previous.start + 1;
        uint32_t raw_len = p->previous.length >= 2 ? p->previous.length - 2 : 0;
        int32_t offset = chunk_intern_string(p->chunk, raw, raw_len);
        if (offset < 0) {
            error_previous(p, "Arena de strings excedida.");
            return expr_type(SI_TYPE_STR);
        }
        emit_constant(p, si_val_str(p->chunk->str_arena + offset));
        return expr_type(SI_TYPE_STR);
    }

    if (match_token(p, TOKEN_KW_TRUE)) {
        emit_byte(p, OP_TRUE);
        return expr_type(SI_TYPE_BOOL);
    }

    if (match_token(p, TOKEN_KW_FALSE)) {
        emit_byte(p, OP_FALSE);
        return expr_type(SI_TYPE_BOOL);
    }

    if (match_token(p, TOKEN_LPAREN)) {
        SiExprType t = parse_expression(p);
        consume(p, TOKEN_RPAREN, "Esperado ')' apos expressao entre parenteses.");
        return t;
    }

    /* Built-in constructors: vec2(...), vec3(...), quat(...), color(...) */
    if (match_token(p, TOKEN_KW_VEC2) || match_token(p, TOKEN_KW_VEC3) ||
        match_token(p, TOKEN_KW_QUAT) || match_token(p, TOKEN_KW_COLOR)) {
        SiToken ctor = p->previous;
        consume(p, TOKEN_LPAREN, "Esperado '(' para chamar o construtor do tipo.");
        return parse_call(p, ctor);
    }

    if (match_token(p, TOKEN_IDENTIFIER)) {
        SiToken ident = p->previous;

        /* 1. Function call or struct constructor */
        if (!p->current.preceded_by_newline && match_token(p, TOKEN_LPAREN)) {
            return parse_call(p, ident);
        }

        /* 2. Variable resolution (current frame local or root-scope global) */
        bool is_global = false;
        int slot = resolve_local(p, ident.start, ident.length);
        SiExprType var_info;

        if (slot >= 0) {
            var_info = p->locals[slot].info;
        } else if (p->function_depth > 0) {
            slot = resolve_global(p, ident.start, ident.length);
            if (slot >= 0) {
                is_global = true;
                var_info = p->globals[slot].info;
            }
        }

        if (slot < 0) {
            error_at(p, &ident, "Variavel nao declarada.");
            return expr_type(SI_TYPE_VOID);
        }

        uint8_t get_op = is_global ? OP_GET_GLOBAL : OP_GET_LOCAL;
        uint8_t set_op = is_global ? OP_SET_GLOBAL : OP_SET_LOCAL;
        uint8_t set_field_op = is_global ? OP_SET_GLOBAL_FIELD : OP_SET_FIELD;
        uint8_t compound_op = 0;

        /* 3. Indexed access: arr[idx] = expr | arr[idx] += expr | arr[idx] */
        if (!p->current.preceded_by_newline && match_token(p, TOKEN_LBRACKET)) {
            if (var_info.type != SI_TYPE_ARRAY) {
                error_at(p, &ident, "Operador '[]' so pode ser usado em arrays.");
            }
            emit_byte(p, get_op);
            emit_byte(p, (uint8_t)slot);

            SiExprType idx_t = parse_expression(p);
            if (!p->had_error && idx_t.type != SI_TYPE_INT && idx_t.type != SI_TYPE_ANY) {
                error_previous(p, "Indice de array deve ser do tipo int.");
            }
            consume(p, TOKEN_RBRACKET, "Esperado ']' apos indice do array.");

            SiExprType elem_info = (var_info.elem_type == SI_TYPE_STRUCT)
                                   ? expr_struct(var_info.struct_idx)
                                   : expr_type(var_info.elem_type);

            if (match_token(p, TOKEN_EQUAL)) {
                SiExprType rhs = parse_expression(p);
                if (!p->had_error && !types_assignable(elem_info.type, rhs.type)) {
                    error_at(p, &ident, "Tipo incompativel na atribuicao do elemento do array.");
                }
                emit_byte(p, OP_SET_INDEX);
                return elem_info;
            } else if (match_compound_assign(p, &compound_op)) {
                emit_byte(p, OP_DUP2);
                emit_byte(p, OP_GET_INDEX);
                parse_expression(p);
                emit_byte(p, compound_op);
                emit_byte(p, OP_SET_INDEX);
                return elem_info;
            } else if (match_inc_dec(p, &compound_op)) {
                if (!is_numeric(elem_info.type)) {
                    error_previous(p, "Operadores '++'/'--' exigem operando numerico (int ou float).");
                }
                emit_byte(p, OP_DUP2);
                emit_byte(p, OP_GET_INDEX);
                emit_one_for_type(p, elem_info.type);
                emit_byte(p, compound_op);
                emit_byte(p, OP_SET_INDEX);
                return elem_info;
            } else {
                emit_byte(p, OP_GET_INDEX);
                return elem_info;
            }
        }

        /* 4. Field access or polymorphic method call via '.' */
        if (!p->current.preceded_by_newline && match_token(p, TOKEN_DOT)) {
            int field_idx = -1;
            SiExprType field_info = expr_type(SI_TYPE_FLOAT);

            if (var_info.type == SI_TYPE_STRUCT && var_info.struct_idx >= 0) {
                SiStructDef* def = &p->chunk->structs[var_info.struct_idx];
                consume(p, TOKEN_IDENTIFIER, "Esperado nome do campo ou metodo apos '.'.");
                SiToken mem_tok = p->previous;

                /* Polymorphic method call: obj.method(args...) */
                if (!p->current.preceded_by_newline && match_token(p, TOKEN_LPAREN)) {
                    int mslot = find_class_method(def, mem_tok.start, mem_tok.length);
                    if (mslot < 0) {
                        error_at(p, &mem_tok, "Metodo inexistente nesta classe/struct.");
                        return expr_type(SI_TYPE_VOID);
                    }
                    SiFunctionEntry* mfn = &p->chunk->functions[def->vtable[mslot]];
                    emit_byte(p, get_op);
                    emit_byte(p, (uint8_t)slot);

                    uint8_t margs = 0;
                    if (!check(p, TOKEN_RPAREN)) {
                        do {
                            if (margs >= 15) {
                                error_current(p, "Maximo de 15 argumentos em chamada de metodo.");
                                break;
                            }
                            parse_expression(p);
                            margs++;
                        } while (match_token(p, TOKEN_COMMA));
                    }
                    consume(p, TOKEN_RPAREN, "Esperado ')' apos argumentos do metodo.");

                    if ((uint8_t)(1 + margs) != mfn->arity) {
                        char msg[128];
                        snprintf(msg, sizeof(msg),
                                 "Metodo '%s.%.*s' espera %u argumento(s), mas recebeu %u.",
                                 def->name, (int)mem_tok.length, mem_tok.start,
                                 (unsigned)(mfn->arity - 1), margs);
                        error_at(p, &mem_tok, msg);
                    }
                    emit_byte(p, OP_CALL_VIRTUAL);
                    emit_byte(p, (uint8_t)mslot);
                    emit_byte(p, (uint8_t)(1 + margs));
                    return expr_type((SiType)mfn->return_type);
                }

                field_idx = find_struct_field(def, mem_tok.start, mem_tok.length);
                if (field_idx < 0) {
                    error_at(p, &mem_tok, "Campo inexistente nesta struct/classe.");
                    return expr_type(SI_TYPE_VOID);
                }
                SiType ft = (SiType)def->field_types[field_idx];
                field_info = (ft == SI_TYPE_STRUCT)
                             ? expr_struct(def->field_struct_types[field_idx])
                             : expr_type(ft);
            } else if (var_info.type == SI_TYPE_VEC2 || var_info.type == SI_TYPE_VEC3 ||
                       var_info.type == SI_TYPE_QUAT || var_info.type == SI_TYPE_COLOR) {
                field_idx = parse_vec_field_index(p, var_info.type);
                field_info = expr_type(SI_TYPE_FLOAT);
            } else {
                error_at(p, &ident, "Operador '.' so pode ser usado em vetores, cores ou structs.");
                return expr_type(SI_TYPE_VOID);
            }

            if (match_token(p, TOKEN_EQUAL)) {
                SiExprType rhs = parse_expression(p);
                if (!p->had_error && !types_assignable(field_info.type, rhs.type)) {
                    char msg[128];
                    snprintf(msg, sizeof(msg),
                             "Tipo incompativel na atribuicao de campo: esperado '%s', obtido '%s'.",
                             si_type_name(field_info.type), si_type_name(rhs.type));
                    error_at(p, &ident, msg);
                }
                emit_byte(p, set_field_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, (uint8_t)field_idx);
                return field_info;
            } else if (match_compound_assign(p, &compound_op)) {
                emit_byte(p, get_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, OP_GET_FIELD);
                emit_byte(p, (uint8_t)field_idx);
                parse_expression(p);
                emit_byte(p, compound_op);
                emit_byte(p, set_field_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, (uint8_t)field_idx);
                return field_info;
            } else if (match_inc_dec(p, &compound_op)) {
                if (!is_numeric(field_info.type)) {
                    error_previous(p, "Operadores '++'/'--' exigem campo numerico (int ou float).");
                }
                emit_byte(p, get_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, OP_GET_FIELD);
                emit_byte(p, (uint8_t)field_idx);
                emit_one_for_type(p, field_info.type);
                emit_byte(p, compound_op);
                emit_byte(p, set_field_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, (uint8_t)field_idx);
                return field_info;
            } else {
                emit_byte(p, get_op);
                emit_byte(p, (uint8_t)slot);
                emit_byte(p, OP_GET_FIELD);
                emit_byte(p, (uint8_t)field_idx);
                return field_info;
            }
        }

        /* 5. Direct assignment, compound assignment, or plain read */
        if (match_token(p, TOKEN_EQUAL)) {
            SiExprType rhs = parse_expression(p);
            if (!p->had_error && !types_assignable(var_info.type, rhs.type)) {
                char msg[128];
                snprintf(msg, sizeof(msg),
                         "Tipo incompativel na atribuicao: variavel e '%s', expressao e '%s'.",
                         si_type_name(var_info.type), si_type_name(rhs.type));
                error_at(p, &ident, msg);
            }
            emit_byte(p, set_op);
            emit_byte(p, (uint8_t)slot);
            return var_info;
        } else if (match_compound_assign(p, &compound_op)) {
            emit_byte(p, get_op);
            emit_byte(p, (uint8_t)slot);
            parse_expression(p);
            emit_byte(p, compound_op);
            emit_byte(p, set_op);
            emit_byte(p, (uint8_t)slot);
            return var_info;
        } else if (match_inc_dec(p, &compound_op)) {
            if (!is_numeric(var_info.type)) {
                error_previous(p, "Operadores '++'/'--' exigem variavel numerica (int ou float).");
            }
            emit_byte(p, get_op);
            emit_byte(p, (uint8_t)slot);
            emit_one_for_type(p, var_info.type);
            emit_byte(p, compound_op);
            emit_byte(p, set_op);
            emit_byte(p, (uint8_t)slot);
            return var_info;
        }

        emit_byte(p, get_op);
        emit_byte(p, (uint8_t)slot);
        return var_info;
    }

    error_current(p, "Expressao esperada.");
    return expr_type(SI_TYPE_VOID);
}

/* Chained postfix operations: transform_get_pos(player).y, points[i].x, etc. */
static SiExprType parse_postfix(SiParser* p) {
    SiExprType t = parse_primary(p);

    for (;;) {
        if (!p->current.preceded_by_newline && match_token(p, TOKEN_DOT)) {
            if (t.type == SI_TYPE_STRUCT && t.struct_idx >= 0) {
                SiStructDef* def = &p->chunk->structs[t.struct_idx];
                consume(p, TOKEN_IDENTIFIER, "Esperado nome do campo ou metodo apos '.'.");
                SiToken mem_tok = p->previous;

                /* Chained polymorphic method call: arr[i].method(args...) */
                if (!p->current.preceded_by_newline && match_token(p, TOKEN_LPAREN)) {
                    int mslot = find_class_method(def, mem_tok.start, mem_tok.length);
                    if (mslot < 0) {
                        error_at(p, &mem_tok, "Metodo inexistente nesta classe/struct.");
                        return expr_type(SI_TYPE_VOID);
                    }
                    SiFunctionEntry* mfn = &p->chunk->functions[def->vtable[mslot]];
                    uint8_t margs = 0;
                    if (!check(p, TOKEN_RPAREN)) {
                        do {
                            if (margs >= 15) {
                                error_current(p, "Maximo de 15 argumentos em chamada de metodo.");
                                break;
                            }
                            parse_expression(p);
                            margs++;
                        } while (match_token(p, TOKEN_COMMA));
                    }
                    consume(p, TOKEN_RPAREN, "Esperado ')' apos argumentos do metodo.");

                    if ((uint8_t)(1 + margs) != mfn->arity) {
                        char msg[128];
                        snprintf(msg, sizeof(msg),
                                 "Metodo '%s.%.*s' espera %u argumento(s), mas recebeu %u.",
                                 def->name, (int)mem_tok.length, mem_tok.start,
                                 (unsigned)(mfn->arity - 1), margs);
                        error_at(p, &mem_tok, msg);
                    }
                    emit_byte(p, OP_CALL_VIRTUAL);
                    emit_byte(p, (uint8_t)mslot);
                    emit_byte(p, (uint8_t)(1 + margs));
                    t = expr_type((SiType)mfn->return_type);
                    continue;
                }

                int field_idx = find_struct_field(def, mem_tok.start, mem_tok.length);
                if (field_idx < 0) {
                    error_at(p, &mem_tok, "Campo inexistente nesta struct/classe.");
                    return expr_type(SI_TYPE_VOID);
                }
                emit_byte(p, OP_GET_FIELD);
                emit_byte(p, (uint8_t)field_idx);
                SiType ft = (SiType)def->field_types[field_idx];
                t = (ft == SI_TYPE_STRUCT)
                    ? expr_struct(def->field_struct_types[field_idx])
                    : expr_type(ft);
            } else if (t.type == SI_TYPE_VEC2 || t.type == SI_TYPE_VEC3 ||
                       t.type == SI_TYPE_QUAT || t.type == SI_TYPE_COLOR ||
                       t.type == SI_TYPE_ANY) {
                int field_idx = parse_vec_field_index(p, t.type);
                emit_byte(p, OP_GET_FIELD);
                emit_byte(p, (uint8_t)field_idx);
                t = expr_type(SI_TYPE_FLOAT);
            } else {
                error_previous(p, "Operador '.' invalido para este tipo.");
                return expr_type(SI_TYPE_VOID);
            }
        } else if (!p->current.preceded_by_newline && match_token(p, TOKEN_LBRACKET)) {
            parse_expression(p);
            consume(p, TOKEN_RBRACKET, "Esperado ']' apos indice.");
            emit_byte(p, OP_GET_INDEX);
            t = (t.type == SI_TYPE_ARRAY)
                ? ((t.elem_type == SI_TYPE_STRUCT) ? expr_struct(t.struct_idx) : expr_type(t.elem_type))
                : expr_type(SI_TYPE_ANY);
        } else {
            break;
        }
    }

    return t;
}

static SiExprType parse_unary(SiParser* p) {
    if (match_token(p, TOKEN_MINUS)) {
        SiToken op = p->previous;
        SiExprType right = parse_unary(p);
        if (!is_numeric(right.type)) {
            error_at(p, &op, "Operador unario '-' exige operando numerico (int ou float).");
            return expr_type(SI_TYPE_VOID);
        }
        emit_byte(p, OP_NEGATE);
        return right;
    }

    if (match_token(p, TOKEN_BANG) || match_token(p, TOKEN_KW_NOT)) {
        SiToken op = p->previous;
        SiExprType right = parse_unary(p);
        if (right.type != SI_TYPE_BOOL && right.type != SI_TYPE_ANY) {
            error_at(p, &op, "Operador logico '!'/'not' exige operando do tipo bool.");
            return expr_type(SI_TYPE_VOID);
        }
        emit_byte(p, OP_NOT);
        return expr_type(SI_TYPE_BOOL);
    }

    return parse_postfix(p);
}

static SiExprType parse_factor(SiParser* p) {
    SiExprType left = parse_unary(p);

    while (match_token(p, TOKEN_STAR) || match_token(p, TOKEN_SLASH)) {
        SiToken op = p->previous;
        SiExprType right = parse_unary(p);

        if (!is_numeric(left.type) || !is_numeric(right.type)) {
            error_at(p, &op, "Operadores '*' e '/' exigem operandos numericos (int ou float).");
            return expr_type(SI_TYPE_VOID);
        }

        emit_byte(p, op.type == TOKEN_STAR ? OP_MUL : OP_DIV);
        SiType res = (left.type == SI_TYPE_FLOAT || right.type == SI_TYPE_FLOAT)
                     ? SI_TYPE_FLOAT : SI_TYPE_INT;
        left = expr_type(res);
    }

    return left;
}

static SiExprType parse_term(SiParser* p) {
    SiExprType left = parse_factor(p);

    while (!p->current.preceded_by_newline &&
           (match_token(p, TOKEN_PLUS) || match_token(p, TOKEN_MINUS))) {
        SiToken op = p->previous;
        SiExprType right = parse_factor(p);

        if (op.type == TOKEN_PLUS && (left.type == SI_TYPE_STR || right.type == SI_TYPE_STR)) {
            emit_byte(p, OP_ADD);
            left = expr_type(SI_TYPE_STR);
        } else if ((left.type == SI_TYPE_VEC2 && right.type == SI_TYPE_VEC2) ||
                   (left.type == SI_TYPE_VEC3 && right.type == SI_TYPE_VEC3)) {
            emit_byte(p, op.type == TOKEN_PLUS ? OP_ADD : OP_SUB);
        } else if (is_numeric(left.type) && is_numeric(right.type)) {
            emit_byte(p, op.type == TOKEN_PLUS ? OP_ADD : OP_SUB);
            SiType res = (left.type == SI_TYPE_FLOAT || right.type == SI_TYPE_FLOAT)
                         ? SI_TYPE_FLOAT : SI_TYPE_INT;
            left = expr_type(res);
        } else {
            error_at(p, &op, "Tipos incompativeis nos operadores '+' / '-'.");
            return expr_type(SI_TYPE_VOID);
        }
    }

    return left;
}

static SiExprType parse_comparison(SiParser* p) {
    SiExprType left = parse_term(p);

    while (match_token(p, TOKEN_LESS) || match_token(p, TOKEN_LESS_EQUAL) ||
           match_token(p, TOKEN_GREATER) || match_token(p, TOKEN_GREATER_EQUAL)) {
        SiToken op = p->previous;
        SiExprType right = parse_term(p);

        if (!is_numeric(left.type) || !is_numeric(right.type)) {
            error_at(p, &op, "Operadores relacionais (<, <=, >, >=) exigem operandos numericos.");
            return expr_type(SI_TYPE_VOID);
        }

        switch (op.type) {
            case TOKEN_LESS:          emit_byte(p, OP_LESS); break;
            case TOKEN_LESS_EQUAL:    emit_byte(p, OP_LESS_EQUAL); break;
            case TOKEN_GREATER:       emit_byte(p, OP_GREATER); break;
            case TOKEN_GREATER_EQUAL: emit_byte(p, OP_GREATER_EQUAL); break;
            default: break;
        }
        left = expr_type(SI_TYPE_BOOL);
    }

    return left;
}

static SiExprType parse_equality(SiParser* p) {
    SiExprType left = parse_comparison(p);

    while (match_token(p, TOKEN_EQUAL_EQUAL) || match_token(p, TOKEN_BANG_EQUAL)) {
        SiToken op = p->previous;
        SiExprType right = parse_comparison(p);

        bool compatible = (left.type == SI_TYPE_ANY || right.type == SI_TYPE_ANY) ||
                          (left.type == right.type) ||
                          (is_numeric(left.type) && is_numeric(right.type));
        if (!compatible) {
            error_at(p, &op, "Tipos incompativeis na comparacao de igualdade (== / !=).");
            return expr_type(SI_TYPE_VOID);
        }

        emit_byte(p, op.type == TOKEN_EQUAL_EQUAL ? OP_EQUAL : OP_NOT_EQUAL);
        left = expr_type(SI_TYPE_BOOL);
    }

    return left;
}

static SiExprType parse_logical_and(SiParser* p) {
    SiExprType left = parse_equality(p);

    while (match_token(p, TOKEN_KW_AND) || match_token(p, TOKEN_AND_AND)) {
        SiToken op = p->previous;
        if (left.type != SI_TYPE_BOOL && left.type != SI_TYPE_ANY) {
            error_at(p, &op, "Operador logico 'and'/'&&' exige operando esquerdo bool.");
            return expr_type(SI_TYPE_VOID);
        }

        uint32_t jump_false = emit_jump(p, OP_JUMP_IF_FALSE);
        SiExprType right = parse_equality(p);
        if (right.type != SI_TYPE_BOOL && right.type != SI_TYPE_ANY) {
            error_at(p, &op, "Operador logico 'and'/'&&' exige operando direito bool.");
            return expr_type(SI_TYPE_VOID);
        }
        uint32_t jump_end = emit_jump(p, OP_JUMP);
        patch_jump(p, jump_false);
        emit_byte(p, OP_FALSE);
        patch_jump(p, jump_end);

        left = expr_type(SI_TYPE_BOOL);
    }

    return left;
}

static SiExprType parse_logical_or(SiParser* p) {
    SiExprType left = parse_logical_and(p);

    while (match_token(p, TOKEN_KW_OR) || match_token(p, TOKEN_OR_OR)) {
        SiToken op = p->previous;
        if (left.type != SI_TYPE_BOOL && left.type != SI_TYPE_ANY) {
            error_at(p, &op, "Operador logico 'or'/'||' exige operando esquerdo bool.");
            return expr_type(SI_TYPE_VOID);
        }

        uint32_t jump_eval_right = emit_jump(p, OP_JUMP_IF_FALSE);
        emit_byte(p, OP_TRUE);
        uint32_t jump_end = emit_jump(p, OP_JUMP);

        patch_jump(p, jump_eval_right);
        SiExprType right = parse_logical_and(p);
        if (right.type != SI_TYPE_BOOL && right.type != SI_TYPE_ANY) {
            error_at(p, &op, "Operador logico 'or'/'||' exige operando direito bool.");
            return expr_type(SI_TYPE_VOID);
        }
        patch_jump(p, jump_end);

        left = expr_type(SI_TYPE_BOOL);
    }

    return left;
}

static SiExprType parse_expression(SiParser* p) {
    return parse_logical_or(p);
}

/* ============================================================================
 * Loop Control (break / continue) and Blocks
 * ============================================================================ */

static void push_loop(SiParser* p, uint32_t continue_target, int loop_scope_depth) {
    if (p->loop_depth >= SI_MAX_LOOP_DEPTH) {
        error_previous(p, "Limite maximo de lacos aninhados excedido.");
        return;
    }
    SiLoopContext* ctx = &p->loops[p->loop_depth++];
    ctx->continue_target = continue_target;
    ctx->scope_depth     = loop_scope_depth;
    ctx->break_count     = 0;
}

static void pop_loop(SiParser* p) {
    if (p->loop_depth <= 0) return;
    SiLoopContext* ctx = &p->loops[--p->loop_depth];
    for (int i = 0; i < ctx->break_count; i++) {
        patch_jump(p, ctx->break_jumps[i]);
    }
}

static void emit_loop_scope_cleanup(SiParser* p, int target_scope_depth) {
    for (int i = (int)p->local_count - 1; i >= 0; i--) {
        if (p->locals[i].scope_depth > target_scope_depth) {
            emit_byte(p, OP_POP);
        } else {
            break;
        }
    }
}

static void parse_block(SiParser* p) {
    consume(p, TOKEN_LBRACE, "Esperado '{' para iniciar o bloco.");
    begin_scope(p);

    while (!check(p, TOKEN_RBRACE) && !check(p, TOKEN_EOF)) {
        parse_declaration(p);
        if (p->panic_mode) synchronize(p);
    }

    consume(p, TOKEN_RBRACE, "Esperado '}' para fechar o bloco.");
    end_scope(p);
}

/* ============================================================================
 * Declarations: Struct, Function (fn), and Variable / Array
 * ============================================================================ */

static void parse_method_declaration(SiParser* p, uint32_t def_idx, bool is_override) {
    SiStructDef* def = &p->chunk->structs[def_idx];
    consume(p, TOKEN_IDENTIFIER, "Esperado nome do metodo apos 'fn'.");
    SiToken fn_name = p->previous;

    if (p->chunk->function_count >= SI_FUNCTIONS_MAX) {
        error_at(p, &fn_name, "Limite maximo de funcoes/metodos atingido.");
        return;
    }

    bool is_init = (fn_name.length == 4 && memcmp(fn_name.start, "init", 4) == 0);
    if (is_init && is_override) {
        error_at(p, &fn_name, "Construtor 'init' nao deve usar 'override'.");
    }

    /* Snapshot globals */
    p->global_count = p->local_count;
    if (p->global_count > 0) {
        memcpy(p->globals, p->locals, sizeof(SiLocal) * p->global_count);
    }

    uint32_t skip_jump = emit_jump(p, OP_JUMP);

    uint32_t func_idx = p->chunk->function_count++;
    SiFunctionEntry* fn_entry = &p->chunk->functions[func_idx];
    memset(fn_entry, 0, sizeof(SiFunctionEntry));
    snprintf(fn_entry->name, sizeof(fn_entry->name), "%.30s__%.*s",
             def->name, (int)(fn_name.length < 30 ? fn_name.length : 30), fn_name.start);
    fn_entry->entry_ip = p->chunk->code_count;
    fn_entry->arity = 0;
    fn_entry->return_type = (uint8_t)SI_TYPE_ANY;

    /* Register into constructor slot or O(1) static vtable */
    if (is_init) {
        def->init_func_idx = (int16_t)func_idx;
    } else {
        int existing = find_class_method(def, fn_name.start, fn_name.length);
        if (is_override) {
            if (existing < 0) {
                error_at(p, &fn_name, "Metodo marcado com 'override' nao existe na classe pai.");
            } else {
                def->vtable[existing] = (int16_t)func_idx;
            }
        } else if (existing >= 0) {
            def->vtable[existing] = (int16_t)func_idx;
        } else {
            if (def->method_count >= SI_MAX_CLASS_METHODS) {
                error_at(p, &fn_name, "Limite maximo de metodos por classe atingido (16).");
            } else {
                uint32_t mslot = def->method_count++;
                uint32_t mlen = fn_name.length < 31 ? fn_name.length : 31;
                memcpy(def->method_names[mslot], fn_name.start, mlen);
                def->method_names[mslot][mlen] = '\0';
                def->vtable[mslot] = (int16_t)func_idx;
            }
        }
    }

    /* Isolate local slots for this method's CallFrame */
    SiLocal saved_locals[SI_VARS_MAX];
    uint32_t saved_local_count = p->local_count;
    if (saved_local_count > 0) {
        memcpy(saved_locals, p->locals, sizeof(SiLocal) * saved_local_count);
    }
    p->local_count = 0;
    p->function_depth++;
    p->scope_depth++;
    p->current_fn_return = SI_TYPE_VOID;

    /* Implicit local slot 0: 'self' typed as the owning class */
    SiToken self_tok = { TOKEN_IDENTIFIER, "self", 4, fn_name.line, false };
    declare_local(p, &self_tok, expr_struct((int)def_idx));
    fn_entry->arity = 1;

    consume(p, TOKEN_LPAREN, "Esperado '(' apos nome do metodo.");
    if (!check(p, TOKEN_RPAREN)) {
        do {
            SiType ptype = SI_TYPE_VOID;
            int pstruct = -1;
            if (!match_builtin_type(p, &ptype)) {
                if (check(p, TOKEN_IDENTIFIER)) {
                    int st = find_struct_def(p->chunk, p->current.start, p->current.length);
                    if (st >= 0) {
                        advance_token(p);
                        ptype = SI_TYPE_STRUCT;
                        pstruct = st;
                    } else {
                        error_current(p, "Esperado tipo valido do parametro.");
                    }
                } else {
                    error_current(p, "Esperado tipo do parametro.");
                }
            }
            consume(p, TOKEN_IDENTIFIER, "Esperado nome do parametro.");
            SiExprType pinfo = (ptype == SI_TYPE_STRUCT) ? expr_struct(pstruct) : expr_type(ptype);
            declare_local(p, &p->previous, pinfo);
            fn_entry->arity++;
        } while (match_token(p, TOKEN_COMMA));
    }
    consume(p, TOKEN_RPAREN, "Esperado ')' apos parametros do metodo.");

    /* Optional explicit return annotation: -> Type */
    if (match_token(p, TOKEN_MINUS)) {
        consume(p, TOKEN_GREATER, "Esperado '>' apos '-' na anotacao de retorno '->'.");
        SiType rtype = SI_TYPE_VOID;
        if (match_builtin_type(p, &rtype)) {
            fn_entry->return_type = (uint8_t)rtype;
            p->current_fn_return = rtype;
        } else if (check(p, TOKEN_IDENTIFIER) &&
                   find_struct_def(p->chunk, p->current.start, p->current.length) >= 0) {
            advance_token(p);
            fn_entry->return_type = (uint8_t)SI_TYPE_STRUCT;
            p->current_fn_return = SI_TYPE_STRUCT;
        } else {
            error_current(p, "Tipo de retorno invalido apos '->'.");
        }
    }

    consume(p, TOKEN_LBRACE, "Esperado '{' para iniciar corpo do metodo.");

    while (!check(p, TOKEN_RBRACE) && !check(p, TOKEN_EOF)) {
        parse_declaration(p);
        if (p->panic_mode) synchronize(p);
    }
    consume(p, TOKEN_RBRACE, "Esperado '}' para fechar corpo do metodo.");

    emit_constant(p, si_val_void());
    emit_byte(p, OP_RETURN);

    if (p->current_fn_return != SI_TYPE_VOID) {
        fn_entry->return_type = (uint8_t)p->current_fn_return;
    }

    p->function_depth--;
    p->scope_depth--;
    p->local_count = saved_local_count;
    if (saved_local_count > 0) {
        memcpy(p->locals, saved_locals, sizeof(SiLocal) * saved_local_count);
    }

    patch_jump(p, skip_jump);
}

static void parse_struct_declaration_ex(SiParser* p, bool is_abstract) {
    if (p->function_depth > 0 || p->scope_depth > 0) {
        error_previous(p, "Structs e classes devem ser declaradas no escopo raiz do script.");
    }

    consume(p, TOKEN_IDENTIFIER, "Esperado nome da struct/classe.");
    SiToken sname = p->previous;

    if (p->chunk->struct_count >= SI_MAX_STRUCT_DEFS) {
        error_at(p, &sname, "Limite maximo de definicoes de struct/classe atingido.");
        return;
    }

    uint32_t def_idx = p->chunk->struct_count++;
    SiStructDef* def = &p->chunk->structs[def_idx];
    memset(def, 0, sizeof(SiStructDef));
    def->is_abstract   = is_abstract;
    def->parent_struct = -1;
    def->init_func_idx = -1;
    for (int m = 0; m < SI_MAX_CLASS_METHODS; m++) def->vtable[m] = -1;

    uint32_t len = sname.length < 63 ? sname.length : 63;
    memcpy(def->name, sname.start, len);
    def->name[len] = '\0';

    /* Optional single inheritance: class Child : Parent */
    if (match_token(p, TOKEN_COLON)) {
        consume(p, TOKEN_IDENTIFIER, "Esperado nome da classe pai apos ':'.");
        int parent_idx = find_struct_def(p->chunk, p->previous.start, p->previous.length);
        if (parent_idx < 0 || parent_idx == (int)def_idx) {
            error_previous(p, "Classe pai nao encontrada ou heranca circular invalida.");
        } else {
            const SiStructDef* parent = &p->chunk->structs[parent_idx];
            def->parent_struct = (int16_t)parent_idx;
            /* Inherit parent's exact field prefix (O(1) offset compatibility) */
            def->field_count = parent->field_count;
            memcpy(def->fields, parent->fields, sizeof(def->fields));
            memcpy(def->field_types, parent->field_types, sizeof(def->field_types));
            memcpy(def->field_struct_types, parent->field_struct_types, sizeof(def->field_struct_types));
            /* Inherit parent's vtable & constructor */
            def->init_func_idx = parent->init_func_idx;
            def->method_count = parent->method_count;
            memcpy(def->method_names, parent->method_names, sizeof(def->method_names));
            memcpy(def->vtable, parent->vtable, sizeof(def->vtable));
        }
    }

    consume(p, TOKEN_LBRACE, "Esperado '{' para abrir corpo da struct/classe.");

    while (!check(p, TOKEN_RBRACE) && !check(p, TOKEN_EOF)) {
        if (match_token(p, TOKEN_KW_OVERRIDE)) {
            consume(p, TOKEN_KW_FN, "Esperado 'fn' apos 'override'.");
            parse_method_declaration(p, def_idx, true);
            continue;
        }
        if (match_token(p, TOKEN_KW_FN)) {
            parse_method_declaration(p, def_idx, false);
            continue;
        }

        SiType ftype = SI_TYPE_VOID;
        int fstruct = -1;

        if (!match_builtin_type(p, &ftype)) {
            if (check(p, TOKEN_IDENTIFIER)) {
                int nested = find_struct_def(p->chunk, p->current.start, p->current.length);
                if (nested >= 0) {
                    advance_token(p);
                    ftype = SI_TYPE_STRUCT;
                    fstruct = nested;
                } else {
                    error_current(p, "Esperado tipo valido do campo ou 'fn' na classe/struct.");
                    break;
                }
            } else {
                error_current(p, "Esperado campo ou metodo dentro da classe/struct.");
                break;
            }
        }

        consume(p, TOKEN_IDENTIFIER, "Esperado nome do campo na classe/struct.");
        if (def->field_count >= SI_MAX_STRUCT_FIELDS) {
            error_previous(p, "Limite maximo de campos por classe/struct atingido (16).");
        } else {
            uint32_t flen = p->previous.length < 31 ? p->previous.length : 31;
            uint32_t fi = def->field_count++;
            memcpy(def->fields[fi], p->previous.start, flen);
            def->fields[fi][flen] = '\0';
            def->field_types[fi] = (uint8_t)ftype;
            def->field_struct_types[fi] = (int16_t)fstruct;
        }

        match_token(p, TOKEN_COMMA);
        match_token(p, TOKEN_SEMICOLON);
    }

    consume(p, TOKEN_RBRACE, "Esperado '}' para fechar definicao da classe/struct.");
}

static void parse_struct_declaration(SiParser* p) {
    parse_struct_declaration_ex(p, false);
}

static void parse_function_declaration(SiParser* p) {
    if (p->function_depth > 0 || p->scope_depth > 0) {
        error_previous(p, "Funcoes devem ser declaradas no escopo raiz do script.");
    }

    consume(p, TOKEN_IDENTIFIER, "Esperado nome da funcao apos 'fn'.");
    SiToken fn_name = p->previous;

    if (p->chunk->function_count >= SI_FUNCTIONS_MAX) {
        error_at(p, &fn_name, "Limite maximo de funcoes atingido.");
        return;
    }

    /* Snapshot global variables declared so far in root scope */
    p->global_count = p->local_count;
    if (p->global_count > 0) {
        memcpy(p->globals, p->locals, sizeof(SiLocal) * p->global_count);
    }

    /* Jump over the function body during linear top-level execution */
    uint32_t skip_jump = emit_jump(p, OP_JUMP);

    uint32_t func_idx = p->chunk->function_count++;
    SiFunctionEntry* fn_entry = &p->chunk->functions[func_idx];
    memset(fn_entry, 0, sizeof(SiFunctionEntry));
    uint32_t len = fn_name.length < 63 ? fn_name.length : 63;
    memcpy(fn_entry->name, fn_name.start, len);
    fn_entry->name[len] = '\0';
    fn_entry->entry_ip = p->chunk->code_count;
    fn_entry->arity = 0;
    fn_entry->return_type = (uint8_t)SI_TYPE_ANY;

    /* Isolate local slots for this function's CallFrame */
    SiLocal saved_locals[SI_VARS_MAX];
    uint32_t saved_local_count = p->local_count;
    if (saved_local_count > 0) {
        memcpy(saved_locals, p->locals, sizeof(SiLocal) * saved_local_count);
    }
    p->local_count = 0;
    p->function_depth++;
    p->scope_depth++;
    p->current_fn_return = SI_TYPE_VOID;

    consume(p, TOKEN_LPAREN, "Esperado '(' apos nome da funcao.");
    if (!check(p, TOKEN_RPAREN)) {
        do {
            SiType ptype = SI_TYPE_VOID;
            int pstruct = -1;
            if (!match_builtin_type(p, &ptype)) {
                if (check(p, TOKEN_IDENTIFIER)) {
                    int st = find_struct_def(p->chunk, p->current.start, p->current.length);
                    if (st >= 0) {
                        advance_token(p);
                        ptype = SI_TYPE_STRUCT;
                        pstruct = st;
                    } else {
                        error_current(p, "Esperado tipo valido do parametro.");
                    }
                } else {
                    error_current(p, "Esperado tipo do parametro (ex: int, float, vec3, entity ou struct).");
                }
            }
            consume(p, TOKEN_IDENTIFIER, "Esperado nome do parametro.");
            SiExprType pinfo = (ptype == SI_TYPE_STRUCT) ? expr_struct(pstruct) : expr_type(ptype);
            declare_local(p, &p->previous, pinfo);
            fn_entry->arity++;
        } while (match_token(p, TOKEN_COMMA));
    }
    consume(p, TOKEN_RPAREN, "Esperado ')' apos parametros da funcao.");
    consume(p, TOKEN_LBRACE, "Esperado '{' para iniciar corpo da funcao.");

    while (!check(p, TOKEN_RBRACE) && !check(p, TOKEN_EOF)) {
        parse_declaration(p);
        if (p->panic_mode) synchronize(p);
    }
    consume(p, TOKEN_RBRACE, "Esperado '}' ao final da funcao.");

    /* Store inferred return type */
    fn_entry->return_type = (uint8_t)(p->current_fn_return == SI_TYPE_VOID ? SI_TYPE_VOID : p->current_fn_return);

    /* Implicit void return if execution reaches end of function without return */
    emit_constant(p, si_val_void());
    emit_byte(p, OP_RETURN);

    /* Restore root-scope compilation context */
    p->scope_depth--;
    p->function_depth--;
    p->local_count = saved_local_count;
    if (saved_local_count > 0) {
        memcpy(p->locals, saved_locals, sizeof(SiLocal) * saved_local_count);
    }

    patch_jump(p, skip_jump);
}

static void parse_var_declaration(SiParser* p, SiType var_type, int struct_idx) {
    consume(p, TOKEN_IDENTIFIER, "Esperado nome da variavel apos o tipo.");
    SiToken name_tok = p->previous;

    /* Fixed-size array declaration: e.g. entity squad[4], vec3 points[4], Soldier unit[4] */
    if (match_token(p, TOKEN_LBRACKET)) {
        consume(p, TOKEN_INT_LIT, "Esperado tamanho inteiro constante dentro de '['.");
        int size = (int)strtol(p->previous.start, nullptr, 10);
        if (size <= 0 || size > SI_MAX_ARRAY_LEN) {
            error_previous(p, "Tamanho de array invalido (permitido: 1 a 64).");
            size = 1;
        }
        consume(p, TOKEN_RBRACKET, "Esperado ']' apos tamanho do array.");
        declare_local(p, &name_tok, expr_array(var_type, struct_idx));
        emit_byte(p, OP_NEW_ARRAY);
        emit_byte(p, (uint8_t)size);
        return;
    }

    SiExprType info = (var_type == SI_TYPE_STRUCT) ? expr_struct(struct_idx) : expr_type(var_type);

    if (match_token(p, TOKEN_EQUAL)) {
        SiExprType rhs = parse_expression(p);
        if (!p->had_error && (!types_assignable(var_type, rhs.type) ||
            (var_type == SI_TYPE_STRUCT && rhs.type == SI_TYPE_STRUCT &&
             !is_struct_assignable(p->chunk, struct_idx, rhs.struct_idx)))) {
            char msg[128];
            snprintf(msg, sizeof(msg),
                     "Tipo incompativel na declaracao: esperado '%s', obtido '%s'.",
                     si_type_name(var_type), si_type_name(rhs.type));
            error_at(p, &name_tok, msg);
            return;
        }
        declare_local(p, &name_tok, info);
    } else if (var_type == SI_TYPE_STRUCT && struct_idx >= 0) {
        /* Auto-instantiate struct: e.g. Soldier s1 (forbidden for abstract classes) */
        if (p->chunk->structs[struct_idx].is_abstract) {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "Classe abstrata '%s' nao pode ser instanciada diretamente; inicialize com uma subclasse.",
                     p->chunk->structs[struct_idx].name);
            error_at(p, &name_tok, msg);
            return;
        }
        emit_byte(p, OP_NEW_STRUCT);
        emit_byte(p, (uint8_t)struct_idx);
        declare_local(p, &name_tok, info);
    } else {
        error_current(p, "Esperado '=' na inicializacao da variavel.");
    }
}

/* ============================================================================
 * Statements (if, while, for, break, continue, return, blocks, expressions)
 * ============================================================================ */

static void parse_if_statement(SiParser* p) {
    SiToken if_tok = p->previous;
    SiExprType cond = parse_expression(p);
    if (!p->had_error && cond.type != SI_TYPE_BOOL && cond.type != SI_TYPE_ANY) {
        error_at(p, &if_tok, "A condicao do 'if' deve resultar em um valor bool.");
    }

    uint32_t then_jump = emit_jump(p, OP_JUMP_IF_FALSE);
    parse_block(p);

    if (match_token(p, TOKEN_KW_ELSE)) {
        uint32_t else_jump = emit_jump(p, OP_JUMP);
        patch_jump(p, then_jump);

        if (match_token(p, TOKEN_KW_IF)) {
            parse_if_statement(p);
        } else {
            parse_block(p);
        }
        patch_jump(p, else_jump);
    } else {
        patch_jump(p, then_jump);
    }
}

static void parse_while_statement(SiParser* p) {
    SiToken while_tok = p->previous;
    uint32_t loop_start = p->chunk->code_count;

    SiExprType cond = parse_expression(p);
    if (!p->had_error && cond.type != SI_TYPE_BOOL && cond.type != SI_TYPE_ANY) {
        error_at(p, &while_tok, "A condicao do 'while' deve resultar em um valor bool.");
    }

    uint32_t exit_jump = emit_jump(p, OP_JUMP_IF_FALSE);

    push_loop(p, loop_start, p->scope_depth);
    parse_block(p);
    emit_loop(p, loop_start);

    patch_jump(p, exit_jump);
    pop_loop(p);
}

static void parse_for_statement(SiParser* p) {
    /* Syntax: for int i = 0, i < 10, i += 1 { ... } */
    begin_scope(p);

    SiType init_type = SI_TYPE_VOID;
    if (match_builtin_type(p, &init_type)) {
        parse_var_declaration(p, init_type, -1);
    } else {
        parse_expression(p);
        emit_byte(p, OP_POP);
    }
    consume(p, TOKEN_COMMA, "Esperado ',' apos inicializador do laco 'for'.");

    uint32_t cond_start = p->chunk->code_count;
    SiExprType cond = parse_expression(p);
    if (!p->had_error && cond.type != SI_TYPE_BOOL && cond.type != SI_TYPE_ANY) {
        error_previous(p, "A condicao do 'for' deve resultar em um valor bool.");
    }
    consume(p, TOKEN_COMMA, "Esperado ',' apos condicao do laco 'for'.");

    uint32_t exit_jump = emit_jump(p, OP_JUMP_IF_FALSE);
    uint32_t body_jump = emit_jump(p, OP_JUMP);

    /* Increment clause (target of loop-end and 'continue') */
    uint32_t increment_start = p->chunk->code_count;
    parse_expression(p);
    emit_byte(p, OP_POP);
    emit_loop(p, cond_start);

    patch_jump(p, body_jump);

    push_loop(p, increment_start, p->scope_depth);
    parse_block(p);
    emit_loop(p, increment_start);

    patch_jump(p, exit_jump);
    pop_loop(p);

    end_scope(p);
}

static void parse_break_statement(SiParser* p) {
    if (p->loop_depth == 0) {
        error_previous(p, "Nao e permitido usar 'break' fora de um laco.");
        return;
    }
    SiLoopContext* ctx = &p->loops[p->loop_depth - 1];
    if (ctx->break_count >= SI_MAX_LOOP_BREAKS) {
        error_previous(p, "Muitos comandos 'break' dentro do mesmo laco.");
        return;
    }
    emit_loop_scope_cleanup(p, ctx->scope_depth);
    ctx->break_jumps[ctx->break_count++] = emit_jump(p, OP_JUMP);
}

static void parse_continue_statement(SiParser* p) {
    if (p->loop_depth == 0) {
        error_previous(p, "Nao e permitido usar 'continue' fora de um laco.");
        return;
    }
    SiLoopContext* ctx = &p->loops[p->loop_depth - 1];
    emit_loop_scope_cleanup(p, ctx->scope_depth);
    emit_loop(p, ctx->continue_target);
}

static void parse_return_statement(SiParser* p) {
    if (p->function_depth == 0) {
        error_previous(p, "Nao e permitido usar 'return' fora de uma funcao.");
        return;
    }

    if (check(p, TOKEN_RBRACE) || check(p, TOKEN_SEMICOLON) || p->current.preceded_by_newline) {
        emit_constant(p, si_val_void());
    } else {
        SiExprType ret = parse_expression(p);
        if (p->current_fn_return == SI_TYPE_VOID) {
            p->current_fn_return = ret.type;
        }
    }
    emit_byte(p, OP_RETURN);
}

static void parse_statement(SiParser* p) {
    while (match_token(p, TOKEN_SEMICOLON)) {}
    if (check(p, TOKEN_EOF) || check(p, TOKEN_RBRACE)) return;

    if (match_token(p, TOKEN_KW_IF)) {
        parse_if_statement(p);
    } else if (match_token(p, TOKEN_KW_WHILE)) {
        parse_while_statement(p);
    } else if (match_token(p, TOKEN_KW_FOR)) {
        parse_for_statement(p);
    } else if (match_token(p, TOKEN_KW_BREAK)) {
        parse_break_statement(p);
    } else if (match_token(p, TOKEN_KW_CONTINUE)) {
        parse_continue_statement(p);
    } else if (match_token(p, TOKEN_KW_RETURN)) {
        parse_return_statement(p);
    } else if (check(p, TOKEN_LBRACE)) {
        parse_block(p);
    } else {
        parse_expression(p);
        emit_byte(p, OP_POP);
    }

    match_token(p, TOKEN_SEMICOLON);
}

/* ============================================================================
 * Module Imports ('use "file.si"' / 'use structs from "file.si"')
 * Resolved entirely at compile time — zero changes to the VM or .sic format.
 * ============================================================================ */

static void extract_dir(const char* filepath, char* out_dir, size_t out_size) {
    const char* last_sep = nullptr;
    for (const char* p = filepath; *p; p++) {
        if (*p == '/' || *p == '\\') last_sep = p;
    }
    if (!last_sep) {
        out_dir[0] = '\0';
        return;
    }
    size_t len = (size_t)(last_sep - filepath + 1);
    if (len >= out_size) len = out_size - 1;
    memcpy(out_dir, filepath, len);
    out_dir[len] = '\0';
}

static char* read_source_file_alloc(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return nullptr; }
    long size = ftell(f);
    if (size < 0) { fclose(f); return nullptr; }
    rewind(f);

    char* buffer = (char*)malloc((size_t)size + 1);
    if (!buffer) { fclose(f); return nullptr; }
    size_t n = fread(buffer, 1, (size_t)size, f);
    buffer[n] = '\0';
    fclose(f);
    return buffer;
}

static bool has_imported(const SiParser* p, const char* path, SiImportMode mode) {
    for (uint32_t i = 0; i < p->import_count; i++) {
        if (strcmp(p->imports[i].path, path) == 0 &&
            (p->imports[i].mode == SI_IMPORT_ALL || p->imports[i].mode == mode)) {
            return true;
        }
    }
    return false;
}

static void record_import(SiParser* p, const char* path, SiImportMode mode) {
    if (p->import_count >= SI_MAX_IMPORTS) return;
    snprintf(p->imports[p->import_count].path, sizeof(p->imports[0].path), "%s", path);
    p->imports[p->import_count].mode = mode;
    p->import_count++;
}

/* Skips tokens inside a balanced '{ ... }' block without emitting bytecode */
static void skip_balanced_block(SiParser* p) {
    int depth = 0;
    if (!match_token(p, TOKEN_LBRACE)) return;
    depth = 1;
    while (depth > 0 && !check(p, TOKEN_EOF)) {
        if (check(p, TOKEN_LBRACE)) depth++;
        else if (check(p, TOKEN_RBRACE)) depth--;
        advance_token(p);
    }
}

/* Skips a top-level item when filtering selective imports */
static void skip_top_level_item(SiParser* p) {
    if (check(p, TOKEN_LBRACE)) {
        skip_balanced_block(p);
        return;
    }
    advance_token(p);
    while (!check(p, TOKEN_EOF)) {
        if (check(p, TOKEN_LBRACE)) {
            skip_balanced_block(p);
            return;
        }
        if (check(p, TOKEN_KW_STRUCT) || check(p, TOKEN_KW_FN) || check(p, TOKEN_KW_USE)) {
            return;
        }
        advance_token(p);
    }
}

static void parse_use_declaration(SiParser* p) {
    SiToken use_tok = p->previous;
    if (p->function_depth > 0 || p->scope_depth > 0) {
        error_at(p, &use_tok, "'use' deve ser declarado no escopo raiz do script.");
        return;
    }

    SiImportMode mode = SI_IMPORT_ALL;
    char requested[SI_MAX_IMPORT_NAMES][64];
    bool found_req[SI_MAX_IMPORT_NAMES];
    int  req_count = 0;

    if (match_token(p, TOKEN_STRING_LIT)) {
        /* use "file.si" */
        mode = SI_IMPORT_ALL;
    } else {
        /* use structs from "file.si" | use fns from "file.si" | use A, B from "file.si" */
        consume(p, TOKEN_IDENTIFIER, "Esperado caminho \"arquivo.si\", 'structs', 'fns' ou nome de simbolo apos 'use'.");
        SiToken first = p->previous;

        if (first.length == 7 && memcmp(first.start, "structs", 7) == 0 && check(p, TOKEN_KW_FROM)) {
            mode = SI_IMPORT_STRUCTS_ONLY;
        } else if ((first.length == 3 && memcmp(first.start, "fns", 3) == 0 && check(p, TOKEN_KW_FROM)) ||
                   (first.length == 9 && memcmp(first.start, "functions", 9) == 0 && check(p, TOKEN_KW_FROM))) {
            mode = SI_IMPORT_FNS_ONLY;
        } else {
            mode = SI_IMPORT_NAMED;
            uint32_t len = first.length < 63 ? first.length : 63;
            memcpy(requested[0], first.start, len);
            requested[0][len] = '\0';
            found_req[0] = false;
            req_count = 1;

            while (match_token(p, TOKEN_COMMA)) {
                consume(p, TOKEN_IDENTIFIER, "Esperado nome de simbolo apos ',' em 'use'.");
                if (req_count < SI_MAX_IMPORT_NAMES) {
                    uint32_t nlen = p->previous.length < 63 ? p->previous.length : 63;
                    memcpy(requested[req_count], p->previous.start, nlen);
                    requested[req_count][nlen] = '\0';
                    found_req[req_count] = false;
                    req_count++;
                }
            }
        }

        consume(p, TOKEN_KW_FROM, "Esperado 'from' antes do caminho do arquivo em 'use'.");
        consume(p, TOKEN_STRING_LIT, "Esperado caminho entre aspas (ex: \"lib.si\") apos 'from'.");
    }

    if (p->had_error) return;

    /* Extract unquoted path */
    SiToken path_tok = p->previous;
    char rel_path[512];
    uint32_t plen = path_tok.length >= 2 ? path_tok.length - 2 : 0;
    if (plen >= sizeof(rel_path)) plen = sizeof(rel_path) - 1;
    memcpy(rel_path, path_tok.start + 1, plen);
    rel_path[plen] = '\0';

    if (p->import_depth >= SI_MAX_IMPORT_DEPTH) {
        error_at(p, &path_tok, "Profundidade maxima de 'use' excedida (possivel ciclo de imports).");
        return;
    }

    /* Resolve relative to current source file directory, falling back to CWD */
    char resolved[512];
    char* source_buf = nullptr;
    if (p->current_dir[0] != '\0') {
        snprintf(resolved, sizeof(resolved), "%.255s%.255s", p->current_dir, rel_path);
        source_buf = read_source_file_alloc(resolved);
    }
    if (!source_buf) {
        snprintf(resolved, sizeof(resolved), "%s", rel_path);
        source_buf = read_source_file_alloc(resolved);
    }
    if (!source_buf) {
        char msg[256];
        snprintf(msg, sizeof(msg), "Nao foi possivel abrir o modulo '%.180s'.", rel_path);
        error_at(p, &path_tok, msg);
        return;
    }

    /* Skip duplicate non-named imports */
    if (mode != SI_IMPORT_NAMED && has_imported(p, resolved, mode)) {
        free(source_buf);
        return;
    }
    if (mode != SI_IMPORT_NAMED) {
        record_import(p, resolved, mode);
    }

    /* Save current lexer state and switch to the imported module */
    SiLexer saved_lexer   = p->lexer;
    SiToken saved_current = p->current;
    SiToken saved_prev    = p->previous;
    char    saved_dir[512];
    memcpy(saved_dir, p->current_dir, sizeof(saved_dir));

    extract_dir(resolved, p->current_dir, sizeof(p->current_dir));
    si_lexer_init(&p->lexer, source_buf);
    p->import_depth++;
    advance_token(p);

    while (!check(p, TOKEN_EOF)) {
        while (match_token(p, TOKEN_SEMICOLON)) {}
        if (check(p, TOKEN_EOF)) break;

        if (mode == SI_IMPORT_ALL) {
            if (check(p, TOKEN_KW_STRUCT)) {
                /* Skip if struct was already imported earlier */
                SiLexer peek_lex = p->lexer;
                SiToken peek_name = si_lexer_next_token(&peek_lex);
                if (peek_name.type == TOKEN_IDENTIFIER &&
                    find_struct_def(p->chunk, peek_name.start, peek_name.length) >= 0) {
                    skip_top_level_item(p);
                } else {
                    parse_declaration(p);
                }
            } else if (check(p, TOKEN_KW_FN)) {
                SiLexer peek_lex = p->lexer;
                SiToken peek_name = si_lexer_next_token(&peek_lex);
                if (peek_name.type == TOKEN_IDENTIFIER &&
                    find_function(p->chunk, peek_name.start, peek_name.length) >= 0) {
                    skip_top_level_item(p);
                } else {
                    parse_declaration(p);
                }
            } else {
                parse_declaration(p);
            }
        } else if (mode == SI_IMPORT_STRUCTS_ONLY) {
            if (match_token(p, TOKEN_KW_STRUCT) || match_token(p, TOKEN_KW_CLASS)) {
                if (check(p, TOKEN_IDENTIFIER) &&
                    find_struct_def(p->chunk, p->current.start, p->current.length) >= 0) {
                    skip_top_level_item(p);
                } else {
                    parse_struct_declaration(p);
                }
            } else if (match_token(p, TOKEN_KW_USE)) {
                parse_use_declaration(p);
            } else {
                skip_top_level_item(p);
            }
        } else if (mode == SI_IMPORT_FNS_ONLY) {
            if (match_token(p, TOKEN_KW_FN)) {
                if (check(p, TOKEN_IDENTIFIER) &&
                    find_function(p->chunk, p->current.start, p->current.length) >= 0) {
                    skip_top_level_item(p);
                } else {
                    parse_function_declaration(p);
                }
            } else if (match_token(p, TOKEN_KW_USE)) {
                parse_use_declaration(p);
            } else {
                skip_top_level_item(p);
            }
        } else { /* SI_IMPORT_NAMED */
            if (match_token(p, TOKEN_KW_STRUCT) || match_token(p, TOKEN_KW_CLASS)) {
                int match_i = -1;
                if (check(p, TOKEN_IDENTIFIER)) {
                    for (int k = 0; k < req_count; k++) {
                        if (strlen(requested[k]) == p->current.length &&
                            memcmp(requested[k], p->current.start, p->current.length) == 0) {
                            match_i = k;
                            break;
                        }
                    }
                }
                if (match_i >= 0) {
                    found_req[match_i] = true;
                    if (find_struct_def(p->chunk, p->current.start, p->current.length) >= 0) {
                        skip_top_level_item(p);
                    } else {
                        parse_struct_declaration(p);
                    }
                } else {
                    skip_top_level_item(p);
                }
            } else if (match_token(p, TOKEN_KW_FN)) {
                int match_i = -1;
                if (check(p, TOKEN_IDENTIFIER)) {
                    for (int k = 0; k < req_count; k++) {
                        if (strlen(requested[k]) == p->current.length &&
                            memcmp(requested[k], p->current.start, p->current.length) == 0) {
                            match_i = k;
                            break;
                        }
                    }
                }
                if (match_i >= 0) {
                    found_req[match_i] = true;
                    if (find_function(p->chunk, p->current.start, p->current.length) >= 0) {
                        skip_top_level_item(p);
                    } else {
                        parse_function_declaration(p);
                    }
                } else {
                    skip_top_level_item(p);
                }
            } else {
                skip_top_level_item(p);
            }
        }

        if (p->panic_mode) synchronize(p);
    }

    /* Restore parent file lexer state */
    p->import_depth--;
    p->lexer    = saved_lexer;
    p->current  = saved_current;
    p->previous = saved_prev;
    memcpy(p->current_dir, saved_dir, sizeof(saved_dir));
    free(source_buf);

    /* Validate that all explicitly named symbols were found */
    if (mode == SI_IMPORT_NAMED && !p->had_error) {
        for (int k = 0; k < req_count; k++) {
            if (!found_req[k]) {
                char msg[200];
                snprintf(msg, sizeof(msg),
                         "Simbolo '%s' nao encontrado em '%.100s'.",
                         requested[k], rel_path);
                error_at(p, &path_tok, msg);
                break;
            }
        }
    }
}

static void parse_declaration(SiParser* p) {
    while (match_token(p, TOKEN_SEMICOLON)) {}
    if (check(p, TOKEN_EOF) || check(p, TOKEN_RBRACE)) return;

    SiType builtin_type = SI_TYPE_VOID;
    if (match_token(p, TOKEN_KW_USE)) {
        parse_use_declaration(p);
    } else if (match_token(p, TOKEN_KW_ABSTRACT)) {
        consume(p, TOKEN_KW_CLASS, "Esperado 'class' apos 'abstract'.");
        parse_struct_declaration_ex(p, true);
    } else if (match_token(p, TOKEN_KW_STRUCT) || match_token(p, TOKEN_KW_CLASS)) {
        parse_struct_declaration(p);
    } else if (match_token(p, TOKEN_KW_FN)) {
        parse_function_declaration(p);
    } else if (match_builtin_type(p, &builtin_type)) {
        parse_var_declaration(p, builtin_type, -1);
    } else if (check(p, TOKEN_IDENTIFIER)) {
        int st_idx = find_struct_def(p->chunk, p->current.start, p->current.length);
        if (st_idx >= 0) {
            advance_token(p);
            parse_var_declaration(p, SI_TYPE_STRUCT, st_idx);
        } else {
            parse_statement(p);
        }
    } else {
        parse_statement(p);
    }
}

/* ============================================================================
 * Public Compilation Functions
 * ============================================================================ */

static bool compile_source_with_dir(const char* source, const char* base_dir, SiChunk* out_chunk) {
    if (!source || !out_chunk) return false;

    si_chunk_init(out_chunk);

    SiParser parser;
    memset(&parser, 0, sizeof(SiParser));
    si_lexer_init(&parser.lexer, source);
    parser.chunk = out_chunk;
    if (base_dir && base_dir[0] != '\0') {
        snprintf(parser.current_dir, sizeof(parser.current_dir), "%s", base_dir);
    }

    advance_token(&parser);

    while (!check(&parser, TOKEN_EOF)) {
        parse_declaration(&parser);
        if (parser.panic_mode) synchronize(&parser);
    }

    emit_byte(&parser, OP_HALT);

    if (parser.had_error) {
        si_chunk_free(out_chunk);
        return false;
    }

    return true;
}

bool si_compile_source(const char* source, SiChunk* out_chunk) {
    return compile_source_with_dir(source, "", out_chunk);
}

bool si_compile_file(const char* source_path, SiChunk* out_chunk) {
    char* buffer = read_source_file_alloc(source_path);
    if (!buffer) {
        fprintf(stderr, "[Erro] Nao foi possivel abrir o arquivo fonte '%s'.\n", source_path);
        return false;
    }

    char base_dir[512];
    extract_dir(source_path, base_dir, sizeof(base_dir));

    bool ok = compile_source_with_dir(buffer, base_dir, out_chunk);
    free(buffer);
    return ok;
}

/* ============================================================================
 * Binary Serialization (.sic v3) - Save and Load Complete Bytecode
 * ============================================================================ */

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t code_count;
    uint32_t const_count;
    uint32_t str_arena_used;
    uint32_t native_count;
    uint32_t function_count;
    uint32_t struct_count;
    uint32_t var_count;
} SiBinaryHeader;

typedef struct {
    uint32_t type;
    uint64_t payload;
} SiBinaryConst;

bool si_chunk_save(const SiChunk* chunk, const char* output_path) {
    FILE* f = fopen(output_path, "wb");
    if (!f) {
        fprintf(stderr, "[Erro] Nao foi possivel criar o arquivo de bytecode '%s'.\n", output_path);
        return false;
    }

    SiBinaryHeader hdr;
    hdr.magic          = SI_BYTECODE_MAGIC;
    hdr.version        = SI_BYTECODE_VERSION;
    hdr.code_count     = chunk->code_count;
    hdr.const_count    = chunk->const_count;
    hdr.str_arena_used = chunk->str_arena_used;
    hdr.native_count   = chunk->native_count;
    hdr.function_count = chunk->function_count;
    hdr.struct_count   = chunk->struct_count;
    hdr.var_count      = chunk->var_count;

    if (fwrite(&hdr, sizeof(hdr), 1, f) != 1) goto fail;

    if (chunk->code_count > 0) {
        if (fwrite(chunk->code, sizeof(uint8_t), chunk->code_count, f) != chunk->code_count) goto fail;
        if (fwrite(chunk->lines, sizeof(uint32_t), chunk->code_count, f) != chunk->code_count) goto fail;
    }

    if (chunk->str_arena_used > 0) {
        if (fwrite(chunk->str_arena, 1, chunk->str_arena_used, f) != chunk->str_arena_used) goto fail;
    }

    for (uint32_t i = 0; i < chunk->const_count; i++) {
        SiBinaryConst bc;
        bc.type = (uint32_t)chunk->constants[i].type;
        bc.payload = 0;

        switch (chunk->constants[i].type) {
            case SI_TYPE_INT:
                memcpy(&bc.payload, &chunk->constants[i].as.i, sizeof(int64_t));
                break;
            case SI_TYPE_FLOAT:
                memcpy(&bc.payload, &chunk->constants[i].as.f, sizeof(double));
                break;
            case SI_TYPE_BOOL:
                bc.payload = chunk->constants[i].as.b ? 1ULL : 0ULL;
                break;
            case SI_TYPE_STR:
                bc.payload = (uint64_t)(chunk->constants[i].as.s - chunk->str_arena);
                break;
            default:
                break;
        }
        if (fwrite(&bc, sizeof(bc), 1, f) != 1) goto fail;
    }

    if (chunk->native_count > 0) {
        if (fwrite(chunk->native_names, SI_NATIVE_NAME_MAX, chunk->native_count, f) != chunk->native_count) {
            goto fail;
        }
    }

    if (chunk->function_count > 0) {
        if (fwrite(chunk->functions, sizeof(SiFunctionEntry), chunk->function_count, f) != chunk->function_count) {
            goto fail;
        }
    }

    if (chunk->struct_count > 0) {
        if (fwrite(chunk->structs, sizeof(SiStructDef), chunk->struct_count, f) != chunk->struct_count) {
            goto fail;
        }
    }

    fclose(f);
    return true;

fail:
    fclose(f);
    fprintf(stderr, "[Erro] Falha ao escrever bytecode em '%s'.\n", output_path);
    return false;
}

static bool mem_read(const uint8_t* data, size_t size, size_t* offset, void* dst, size_t n) {
    if (*offset + n > size) return false;
    if (n > 0) memcpy(dst, data + *offset, n);
    *offset += n;
    return true;
}

bool si_chunk_load_memory(SiChunk* chunk, const uint8_t* data, size_t size) {
    si_chunk_init(chunk);
    if (!data || size < sizeof(SiBinaryHeader)) return false;

    size_t off = 0;
    SiBinaryHeader hdr;
    if (!mem_read(data, size, &off, &hdr, sizeof(hdr))) goto fail;

    if (hdr.magic != SI_BYTECODE_MAGIC) {
        fprintf(stderr, "[Erro] Buffer de bytecode .sic invalido.\n");
        goto fail;
    }
    if (hdr.version != SI_BYTECODE_VERSION) {
        fprintf(stderr, "[Erro] Versao de bytecode incompativel (%u, esperado %u).\n",
                hdr.version, SI_BYTECODE_VERSION);
        goto fail;
    }
    if (hdr.code_count > SI_CODE_MAX ||
        hdr.const_count > SI_CONSTANTS_MAX ||
        hdr.str_arena_used > SI_STR_ARENA_MAX ||
        hdr.native_count > SI_NATIVES_MAX ||
        hdr.function_count > SI_FUNCTIONS_MAX ||
        hdr.struct_count > SI_MAX_STRUCT_DEFS ||
        hdr.var_count > SI_VARS_MAX) {
        fprintf(stderr, "[Erro] Cabecalho do bytecode excede limites da VM.\n");
        goto fail;
    }

    chunk->code_count         = hdr.code_count;
    chunk->code_capacity      = hdr.code_count;
    chunk->const_count        = hdr.const_count;
    chunk->const_capacity     = hdr.const_count;
    chunk->str_arena_used     = hdr.str_arena_used;
    chunk->str_arena_capacity = hdr.str_arena_used;
    chunk->native_count       = hdr.native_count;
    chunk->function_count     = hdr.function_count;
    chunk->struct_count       = hdr.struct_count;
    chunk->var_count          = hdr.var_count;

    if (hdr.code_count > 0) {
        chunk->code  = (uint8_t*)malloc(hdr.code_count * sizeof(uint8_t));
        chunk->lines = (uint32_t*)malloc(hdr.code_count * sizeof(uint32_t));
        if (!chunk->code || !chunk->lines) goto fail;
        if (!mem_read(data, size, &off, chunk->code, hdr.code_count * sizeof(uint8_t))) goto fail;
        if (!mem_read(data, size, &off, chunk->lines, hdr.code_count * sizeof(uint32_t))) goto fail;
    }

    if (hdr.str_arena_used > 0) {
        chunk->str_arena = (char*)malloc(hdr.str_arena_used);
        if (!chunk->str_arena) goto fail;
        if (!mem_read(data, size, &off, chunk->str_arena, hdr.str_arena_used)) goto fail;
    }

    if (hdr.const_count > 0) {
        chunk->constants = (SiValue*)malloc(hdr.const_count * sizeof(SiValue));
        if (!chunk->constants) goto fail;

        for (uint32_t i = 0; i < hdr.const_count; i++) {
            SiBinaryConst bc;
            if (!mem_read(data, size, &off, &bc, sizeof(bc))) goto fail;

            SiValue val = si_val_void();
            val.type = (SiType)bc.type;
            switch (val.type) {
                case SI_TYPE_INT:
                    memcpy(&val.as.i, &bc.payload, sizeof(int64_t));
                    break;
                case SI_TYPE_FLOAT:
                    memcpy(&val.as.f, &bc.payload, sizeof(double));
                    break;
                case SI_TYPE_BOOL:
                    val.as.b = (bc.payload != 0);
                    break;
                case SI_TYPE_STR:
                    if (bc.payload >= hdr.str_arena_used) goto fail;
                    val.as.s = chunk->str_arena + bc.payload;
                    break;
                default:
                    break;
            }
            chunk->constants[i] = val;
        }
    }

    if (hdr.native_count > 0) {
        if (!mem_read(data, size, &off, chunk->native_names,
                      (size_t)hdr.native_count * SI_NATIVE_NAME_MAX)) goto fail;
    }

    if (hdr.function_count > 0) {
        if (!mem_read(data, size, &off, chunk->functions,
                      (size_t)hdr.function_count * sizeof(SiFunctionEntry))) goto fail;
    }

    if (hdr.struct_count > 0) {
        if (!mem_read(data, size, &off, chunk->structs,
                      (size_t)hdr.struct_count * sizeof(SiStructDef))) goto fail;
    }

    return true;

fail:
    si_chunk_free(chunk);
    return false;
}

bool si_chunk_load(SiChunk* chunk, const char* input_path) {
    si_chunk_init(chunk);

    FILE* f = fopen(input_path, "rb");
    if (!f) {
        fprintf(stderr, "[Erro] Nao foi possivel abrir o bytecode '%s'.\n", input_path);
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long size = ftell(f);
    if (size <= 0) { fclose(f); return false; }
    rewind(f);

    uint8_t* buf = (uint8_t*)malloc((size_t)size);
    if (!buf) { fclose(f); return false; }

    size_t read_bytes = fread(buf, 1, (size_t)size, f);
    fclose(f);

    bool ok = si_chunk_load_memory(chunk, buf, read_bytes);
    free(buf);
    return ok;
}
