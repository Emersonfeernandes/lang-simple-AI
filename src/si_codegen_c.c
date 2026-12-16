#include "si_codegen_c.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * AOT C11 Transpiler Backend (SiChunk -> Pure C11 Stackless Coroutine)
 *
 * Design:
 * - Converts the compiled bytecode into direct C11 statements inside a
 *   switch (ctx->state_pc) state machine (zero VM dispatch loop).
 * - Jump/loop edges use direct C 'goto L_<ip>' so GCC/Clang -O3 -march=native
 *   can optimize tight loops at native C speed.
 * - wait() saves ctx->state_pc = <next_ip>, sets wait_timer, and returns
 *   SI_VM_WAITING immediately (preserving nested fn call frames up to 64 deep).
 * - Hot math/vector natives (vec3, vec3_add, vec3_scale, vec3_distance, math_*)
 *   are emitted as direct inline si_simd_* / <math.h> calls.
 * - All other stdlib natives are resolved once at init and called via direct
 *   C function pointers with zero string lookup and zero malloc.
 * ============================================================================ */

static void write_c_escaped_string(FILE* f, const char* s) {
    fputc('"', f);
    if (s) {
        for (const char* p = s; *p; p++) {
            switch (*p) {
                case '\\': fputs("\\\\", f); break;
                case '"':  fputs("\\\"", f); break;
                case '\n': fputs("\\n", f);  break;
                case '\r': fputs("\\r", f);  break;
                case '\t': fputs("\\t", f);  break;
                default:   fputc(*p, f);     break;
            }
        }
    }
    fputc('"', f);
}

static uint16_t read_u16_at(const uint8_t* code, uint32_t pos) {
    return (uint16_t)(((uint16_t)code[pos] << 8) | code[pos + 1]);
}

static uint32_t instr_length(uint8_t op) {
    switch (op) {
        case OP_CONST:
        case OP_JUMP:
        case OP_JUMP_IF_FALSE:
        case OP_LOOP:
        case OP_CALL:
        case OP_CALL_NATIVE:
        case OP_SET_FIELD:
        case OP_SET_GLOBAL_FIELD:
            return 3;
        case OP_GET_LOCAL:
        case OP_SET_LOCAL:
        case OP_GET_GLOBAL:
        case OP_SET_GLOBAL:
        case OP_GET_FIELD:
        case OP_NEW_ARRAY:
        case OP_NEW_STRUCT:
            return 2;
        default:
            return 1;
    }
}

/* Emits inline C11 fast-paths for hot math/vector/coroutine natives.
 * Returns true if handled inline, false to fall back to bound native pointer. */
static bool emit_inline_native(FILE* f, const char* name, uint8_t argc, uint32_t next_ip) {
    if (strcmp(name, "wait") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _w = vm->stack[--vm->sp]; "
                   "float _s = (_w.type == SI_TYPE_FLOAT) ? (float)_w.as.f : (float)_w.as.i; "
                   "if (_s < 0.0f) _s = 0.0f; "
                   "vm->stack[vm->sp++] = si_val_void(); "
                   "vm->wait_timer = _s; vm->state = SI_VM_WAITING; "
                   "ctx->state_pc = %uU; return SI_VM_WAITING; }\n", next_ip);
        return true;
    }
    if (strcmp(name, "vec3") == 0 && argc == 3) {
        fprintf(f, "        { SiValue _z = vm->stack[--vm->sp], _y = vm->stack[--vm->sp], _x = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_vec3(si_aot_f(_x), si_aot_f(_y), si_aot_f(_z)); }\n");
        return true;
    }
    if (strcmp(name, "vec3_add") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_add(_a.as.v3, _b.as.v3); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "vec3_sub") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_sub(_a.as.v3, _b.as.v3); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "vec3_scale") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _s = vm->stack[--vm->sp], _v = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_scale(_v.as.v3, si_aot_f(_s)); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "vec3_dot") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(si_simd_vec3_dot(_a.as.v3, _b.as.v3)); }\n");
        return true;
    }
    if (strcmp(name, "vec3_cross") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_cross(_a.as.v3, _b.as.v3); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "vec3_lerp") == 0 && argc == 3) {
        fprintf(f, "        { SiValue _t = vm->stack[--vm->sp], _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_lerp(_a.as.v3, _b.as.v3, si_aot_f(_t)); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "vec3_length") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _v = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(si_simd_vec3_length(_v.as.v3)); }\n");
        return true;
    }
    if (strcmp(name, "vec3_distance") == 0 && argc == 2) {
        fprintf(f, "        { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(si_simd_vec3_distance(_a.as.v3, _b.as.v3)); }\n");
        return true;
    }
    if (strcmp(name, "vec3_normalize") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _v = vm->stack[--vm->sp]; "
                   "SiVec3 _r = si_simd_vec3_normalize(_v.as.v3); "
                   "vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); }\n");
        return true;
    }
    if (strcmp(name, "math_sin") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _a = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(sinf(si_aot_f(_a))); }\n");
        return true;
    }
    if (strcmp(name, "math_cos") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _a = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(cosf(si_aot_f(_a))); }\n");
        return true;
    }
    if (strcmp(name, "math_sqrt") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _a = vm->stack[--vm->sp]; float _v = si_aot_f(_a); "
                   "vm->stack[vm->sp++] = si_val_float(_v > 0.0f ? sqrtf(_v) : 0.0f); }\n");
        return true;
    }
    if (strcmp(name, "math_abs") == 0 && argc == 1) {
        fprintf(f, "        { SiValue _a = vm->stack[--vm->sp]; "
                   "vm->stack[vm->sp++] = si_val_float(fabsf(si_aot_f(_a))); }\n");
        return true;
    }
    if (strcmp(name, "time_delta") == 0 && argc == 0) {
        fprintf(f, "        vm->stack[vm->sp++] = si_val_float(ctx->engine ? ctx->engine->delta_time : 0.016f);\n");
        return true;
    }
    if (strcmp(name, "time_elapsed") == 0 && argc == 0) {
        fprintf(f, "        vm->stack[vm->sp++] = si_val_float(ctx->engine ? ctx->engine->elapsed_time : 0.0f);\n");
        return true;
    }
    return false;
}

bool si_codegen_emit_c(const SiChunk* chunk, const char* output_c_path,
                       const char* source_name, bool emit_standalone_main) {
    if (!chunk || !output_c_path || !chunk->code || chunk->code_count == 0) {
        return false;
    }

    FILE* f = fopen(output_c_path, "wb");
    if (!f) {
        fprintf(stderr, "[AOT] Failed to create C output file '%s'.\n", output_c_path);
        return false;
    }

    /* Pass 1: mark every instruction offset that needs a state-machine label */
    bool* is_label = (bool*)calloc(chunk->code_count + 1, sizeof(bool));
    if (!is_label) {
        fclose(f);
        return false;
    }

    is_label[0] = true;
    for (uint32_t i = 0; i < chunk->function_count; i++) {
        if (chunk->functions[i].entry_ip < chunk->code_count) {
            is_label[chunk->functions[i].entry_ip] = true;
        }
    }

    for (uint32_t ip = 0; ip < chunk->code_count; ) {
        uint8_t op = chunk->code[ip];
        uint32_t len = instr_length(op);
        uint32_t next_ip = ip + len;

        if (op == OP_JUMP || op == OP_JUMP_IF_FALSE) {
            uint16_t off = read_u16_at(chunk->code, ip + 1);
            if (next_ip + off <= chunk->code_count) is_label[next_ip + off] = true;
        } else if (op == OP_LOOP) {
            uint16_t off = read_u16_at(chunk->code, ip + 1);
            if (next_ip >= off) is_label[next_ip - off] = true;
        } else if (op == OP_CALL) {
            if (next_ip <= chunk->code_count) is_label[next_ip] = true;
        } else if (op == OP_CALL_NATIVE) {
            uint8_t nat_slot = chunk->code[ip + 1];
            if (nat_slot < chunk->native_count &&
                strcmp(chunk->native_names[nat_slot], "wait") == 0) {
                if (next_ip <= chunk->code_count) is_label[next_ip] = true;
            }
        }
        ip = next_ip;
    }

    /* Emit C11 file header and runtime helpers */
    fprintf(f, "/* Generated by Simple (.si) AOT C11 Transpiler from '%s' */\n",
            source_name ? source_name : "script.si");
    fprintf(f, "#include \"si_common.h\"\n");
    fprintf(f, "#include \"si_simd.h\"\n");
    fprintf(f, "#include \"si_vm.h\"\n");
    fprintf(f, "#include \"si_stdlib.h\"\n\n");
    fprintf(f, "#include <math.h>\n");
    fprintf(f, "#include <stdio.h>\n");
    fprintf(f, "#include <string.h>\n\n");

    fprintf(f, "typedef struct {\n");
    fprintf(f, "    SiVM             vm;\n");
    fprintf(f, "    SiEngineContext* engine;\n");
    fprintf(f, "    uint32_t         state_pc;\n");
    fprintf(f, "} SiAotContext;\n\n");

    fprintf(f, "static inline float si_aot_f(SiValue v) {\n");
    fprintf(f, "    return (v.type == SI_TYPE_FLOAT) ? (float)v.as.f : (float)v.as.i;\n");
    fprintf(f, "}\n\n");
    fprintf(f, "static inline double si_aot_d(SiValue v) {\n");
    fprintf(f, "    return (v.type == SI_TYPE_FLOAT) ? v.as.f : (double)v.as.i;\n");
    fprintf(f, "}\n\n");

    fprintf(f, "static void si_aot_to_cstr(SiValue v, char* buf, size_t sz) {\n");
    fprintf(f, "    switch (v.type) {\n");
    fprintf(f, "        case SI_TYPE_STR:    snprintf(buf, sz, \"%%s\", v.as.s ? v.as.s : \"\"); break;\n");
    fprintf(f, "        case SI_TYPE_INT:    snprintf(buf, sz, \"%%lld\", (long long)v.as.i); break;\n");
    fprintf(f, "        case SI_TYPE_FLOAT:  snprintf(buf, sz, \"%%.2f\", v.as.f); break;\n");
    fprintf(f, "        case SI_TYPE_BOOL:   snprintf(buf, sz, \"%%s\", v.as.b ? \"true\" : \"false\"); break;\n");
    fprintf(f, "        case SI_TYPE_VEC2:   snprintf(buf, sz, \"(%%.2f, %%.2f)\", v.as.v2.x, v.as.v2.y); break;\n");
    fprintf(f, "        case SI_TYPE_VEC3:   snprintf(buf, sz, \"(%%.2f, %%.2f, %%.2f)\", v.as.v3.x, v.as.v3.y, v.as.v3.z); break;\n");
    fprintf(f, "        case SI_TYPE_ENTITY: snprintf(buf, sz, \"entity#0x%%08X\", v.as.handle); break;\n");
    fprintf(f, "        default:             snprintf(buf, sz, \"void\"); break;\n");
    fprintf(f, "    }\n");
    fprintf(f, "}\n\n");

    fprintf(f, "static inline void si_aot_set_field(SiVM* vm, SiValue* target, uint8_t field, SiValue val) {\n");
    fprintf(f, "    if (target->type == SI_TYPE_STRUCT) {\n");
    fprintf(f, "        vm->structs[target->as.struct_id].fields[field] = val;\n");
    fprintf(f, "        return;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    float fv = si_aot_f(val);\n");
    fprintf(f, "    if (target->type == SI_TYPE_VEC3) {\n");
    fprintf(f, "        if (field == 0) target->as.v3.x = fv; else if (field == 1) target->as.v3.y = fv; else target->as.v3.z = fv;\n");
    fprintf(f, "    } else if (target->type == SI_TYPE_VEC2) {\n");
    fprintf(f, "        if (field == 0) target->as.v2.x = fv; else target->as.v2.y = fv;\n");
    fprintf(f, "    } else if (target->type == SI_TYPE_QUAT) {\n");
    fprintf(f, "        if (field == 0) target->as.q.x = fv; else if (field == 1) target->as.q.y = fv; else if (field == 2) target->as.q.z = fv; else target->as.q.w = fv;\n");
    fprintf(f, "    } else if (target->type == SI_TYPE_COLOR) {\n");
    fprintf(f, "        float cl = fv < 0.0f ? 0.0f : (fv > 1.0f ? 1.0f : fv);\n");
    fprintf(f, "        if (field == 0) target->as.c.r = cl; else if (field == 1) target->as.c.g = cl; else if (field == 2) target->as.c.b = cl; else target->as.c.a = cl;\n");
    fprintf(f, "    }\n");
    fprintf(f, "}\n\n");

    /* Native table binding helper (resolves once at init, O(1) at runtime) */
    fprintf(f, "static bool si_aot_init(SiAotContext* ctx, SiEngineContext* engine) {\n");
    fprintf(f, "    si_vm_init(&ctx->vm);\n");
    fprintf(f, "    ctx->engine = engine;\n");
    fprintf(f, "    ctx->vm.user_data = engine;\n");
    fprintf(f, "    si_stdlib_register_all(&ctx->vm);\n");
    fprintf(f, "    ctx->state_pc = 0;\n");
    fprintf(f, "    ctx->vm.frame_count = 1;\n");
    fprintf(f, "    ctx->vm.frames[0].return_ip = 0;\n");
    fprintf(f, "    ctx->vm.frames[0].base_sp = 0;\n");
    fprintf(f, "    ctx->vm.frames[0].discard_return = false;\n");
    if (chunk->native_count > 0) {
        fprintf(f, "    static const char* k_req_natives[%u] = {\n", chunk->native_count);
        for (uint32_t i = 0; i < chunk->native_count; i++) {
            fprintf(f, "        ");
            write_c_escaped_string(f, chunk->native_names[i]);
            fprintf(f, "%s\n", (i + 1 < chunk->native_count) ? "," : "");
        }
        fprintf(f, "    };\n");
        fprintf(f, "    for (uint32_t i = 0; i < %uU; i++) {\n", chunk->native_count);
        fprintf(f, "        for (uint32_t j = 0; j < ctx->vm.native_count; j++) {\n");
        fprintf(f, "            if (strcmp(k_req_natives[i], ctx->vm.natives[j].name) == 0) {\n");
        fprintf(f, "                ctx->vm.bound_natives[i] = ctx->vm.natives[j].fn;\n");
        fprintf(f, "                break;\n");
        fprintf(f, "            }\n");
        fprintf(f, "        }\n");
        fprintf(f, "    }\n");
    }
    fprintf(f, "    return true;\n");
    fprintf(f, "}\n\n");

    /* Emit the stackless coroutine state machine function */
    fprintf(f, "static SiVMState si_aot_step(SiAotContext* ctx, float delta_time) {\n");
    fprintf(f, "    SiVM* vm = &ctx->vm;\n");
    fprintf(f, "    if (vm->state == SI_VM_FINISHED || vm->state == SI_VM_ERROR) return vm->state;\n");
    fprintf(f, "    if (vm->state == SI_VM_WAITING) {\n");
    fprintf(f, "        vm->wait_timer -= delta_time;\n");
    fprintf(f, "        if (vm->wait_timer > 0.0f) return SI_VM_WAITING;\n");
    fprintf(f, "        vm->wait_timer = 0.0f;\n");
    fprintf(f, "        vm->state = SI_VM_RUNNING;\n");
    fprintf(f, "    } else {\n");
    fprintf(f, "        vm->state = SI_VM_RUNNING;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    uint32_t loop_budget = 0;\n");
    fprintf(f, "    (void)loop_budget;\n");
    fprintf(f, "    for (;;) {\n");
    fprintf(f, "        switch (ctx->state_pc) {\n");

    /* Pass 2: emit direct C11 statements for every bytecode instruction */
    for (uint32_t ip = 0; ip < chunk->code_count; ) {
        if (is_label[ip]) {
            fprintf(f, "        case %uU: L_%u:\n", ip, ip);
        }

        uint8_t op = chunk->code[ip];
        uint32_t len = instr_length(op);
        uint32_t next_ip = ip + len;

        switch (op) {
            case OP_CONST: {
                uint16_t cidx = read_u16_at(chunk->code, ip + 1);
                SiValue v = chunk->constants[cidx];
                if (v.type == SI_TYPE_INT) {
                    fprintf(f, "            vm->stack[vm->sp++] = si_val_int(%lldLL);\n", (long long)v.as.i);
                } else if (v.type == SI_TYPE_FLOAT) {
                    fprintf(f, "            vm->stack[vm->sp++] = si_val_float(%.17g);\n", v.as.f);
                } else if (v.type == SI_TYPE_BOOL) {
                    fprintf(f, "            vm->stack[vm->sp++] = si_val_bool(%s);\n", v.as.b ? "true" : "false");
                } else if (v.type == SI_TYPE_STR) {
                    fprintf(f, "            vm->stack[vm->sp++] = si_val_str(");
                    write_c_escaped_string(f, v.as.s);
                    fprintf(f, ");\n");
                } else {
                    fprintf(f, "            vm->stack[vm->sp++] = si_val_void();\n");
                }
                break;
            }
            case OP_TRUE:
                fprintf(f, "            vm->stack[vm->sp++] = si_val_bool(true);\n");
                break;
            case OP_FALSE:
                fprintf(f, "            vm->stack[vm->sp++] = si_val_bool(false);\n");
                break;
            case OP_POP:
                fprintf(f, "            vm->sp--;\n");
                break;
            case OP_DUP2:
                fprintf(f, "            { SiValue _a = vm->stack[vm->sp - 2], _b = vm->stack[vm->sp - 1]; "
                           "vm->stack[vm->sp++] = _a; vm->stack[vm->sp++] = _b; }\n");
                break;
            case OP_GET_LOCAL: {
                uint8_t slot = chunk->code[ip + 1];
                fprintf(f, "            vm->stack[vm->sp++] = vm->stack[vm->frames[vm->frame_count - 1].base_sp + %u];\n", slot);
                break;
            }
            case OP_SET_LOCAL: {
                uint8_t slot = chunk->code[ip + 1];
                fprintf(f, "            vm->stack[vm->frames[vm->frame_count - 1].base_sp + %u] = vm->stack[vm->sp - 1];\n", slot);
                break;
            }
            case OP_GET_GLOBAL: {
                uint8_t slot = chunk->code[ip + 1];
                fprintf(f, "            vm->stack[vm->sp++] = vm->stack[%u];\n", slot);
                break;
            }
            case OP_SET_GLOBAL: {
                uint8_t slot = chunk->code[ip + 1];
                fprintf(f, "            vm->stack[%u] = vm->stack[vm->sp - 1];\n", slot);
                break;
            }
            case OP_GET_FIELD: {
                uint8_t fld = chunk->code[ip + 1];
                fprintf(f, "            { SiValue _t = vm->stack[--vm->sp]; "
                           "if (_t.type == SI_TYPE_STRUCT) vm->stack[vm->sp++] = vm->structs[_t.as.struct_id].fields[%u]; "
                           "else if (_t.type == SI_TYPE_VEC3) vm->stack[vm->sp++] = si_val_float(%s); "
                           "else if (_t.type == SI_TYPE_VEC2) vm->stack[vm->sp++] = si_val_float(%s); "
                           "else if (_t.type == SI_TYPE_COLOR) vm->stack[vm->sp++] = si_val_float(%s); "
                           "else vm->stack[vm->sp++] = si_val_float(%s); }\n",
                           fld,
                           fld == 0 ? "_t.as.v3.x" : (fld == 1 ? "_t.as.v3.y" : "_t.as.v3.z"),
                           fld == 0 ? "_t.as.v2.x" : "_t.as.v2.y",
                           fld == 0 ? "_t.as.c.r" : (fld == 1 ? "_t.as.c.g" : (fld == 2 ? "_t.as.c.b" : "_t.as.c.a")),
                           fld == 0 ? "_t.as.q.x" : (fld == 1 ? "_t.as.q.y" : (fld == 2 ? "_t.as.q.z" : "_t.as.q.w")));
                break;
            }
            case OP_SET_FIELD: {
                uint8_t slot = chunk->code[ip + 1];
                uint8_t fld  = chunk->code[ip + 2];
                fprintf(f, "            si_aot_set_field(vm, &vm->stack[vm->frames[vm->frame_count - 1].base_sp + %u], %u, vm->stack[vm->sp - 1]);\n",
                        slot, fld);
                break;
            }
            case OP_SET_GLOBAL_FIELD: {
                uint8_t slot = chunk->code[ip + 1];
                uint8_t fld  = chunk->code[ip + 2];
                fprintf(f, "            si_aot_set_field(vm, &vm->stack[%u], %u, vm->stack[vm->sp - 1]);\n",
                        slot, fld);
                break;
            }
            case OP_ADD:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "if (_a.type == SI_TYPE_STR || _b.type == SI_TYPE_STR) { "
                           "char _ba[128], _bb[128]; si_aot_to_cstr(_a, _ba, 128); si_aot_to_cstr(_b, _bb, 128); "
                           "char* _dst = vm->temp_strings[vm->temp_str_cursor]; "
                           "vm->temp_str_cursor = (vm->temp_str_cursor + 1) %% SI_TEMP_STR_SLOTS; "
                           "snprintf(_dst, SI_TEMP_STR_LEN, \"%%s%%s\", _ba, _bb); vm->stack[vm->sp++] = si_val_str(_dst); } "
                           "else if (_a.type == SI_TYPE_VEC3) { SiVec3 _r = si_simd_vec3_add(_a.as.v3, _b.as.v3); vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); } "
                           "else if (_a.type == SI_TYPE_VEC2) { vm->stack[vm->sp++] = si_val_vec2(_a.as.v2.x + _b.as.v2.x, _a.as.v2.y + _b.as.v2.y); } "
                           "else if (_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) { vm->stack[vm->sp++] = si_val_int(_a.as.i + _b.as.i); } "
                           "else { vm->stack[vm->sp++] = si_val_float(si_aot_d(_a) + si_aot_d(_b)); } }\n");
                break;
            case OP_SUB:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "if (_a.type == SI_TYPE_VEC3) { SiVec3 _r = si_simd_vec3_sub(_a.as.v3, _b.as.v3); vm->stack[vm->sp++] = si_val_vec3(_r.x, _r.y, _r.z); } "
                           "else if (_a.type == SI_TYPE_VEC2) { vm->stack[vm->sp++] = si_val_vec2(_a.as.v2.x - _b.as.v2.x, _a.as.v2.y - _b.as.v2.y); } "
                           "else if (_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) { vm->stack[vm->sp++] = si_val_int(_a.as.i - _b.as.i); } "
                           "else { vm->stack[vm->sp++] = si_val_float(si_aot_d(_a) - si_aot_d(_b)); } }\n");
                break;
            case OP_MUL:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = (_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) ? si_val_int(_a.as.i * _b.as.i) : si_val_float(si_aot_d(_a) * si_aot_d(_b)); }\n");
                break;
            case OP_DIV:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "if (_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) { "
                           "if (_b.as.i == 0) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "vm->stack[vm->sp++] = si_val_int(_a.as.i / _b.as.i); } else { "
                           "double _dn = si_aot_d(_b); if (_dn == 0.0) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "vm->stack[vm->sp++] = si_val_float(si_aot_d(_a) / _dn); } }\n");
                break;
            case OP_NEGATE:
                fprintf(f, "            { SiValue _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = (_a.type == SI_TYPE_INT) ? si_val_int(-_a.as.i) : si_val_float(-_a.as.f); }\n");
                break;
            case OP_NOT:
                fprintf(f, "            vm->stack[vm->sp - 1] = si_val_bool(!vm->stack[vm->sp - 1].as.b);\n");
                break;
            case OP_EQUAL:
            case OP_NOT_EQUAL:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; bool _eq = false; "
                           "if (_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) _eq = (_a.as.i == _b.as.i); "
                           "else if ((_a.type == SI_TYPE_INT || _a.type == SI_TYPE_FLOAT) && (_b.type == SI_TYPE_INT || _b.type == SI_TYPE_FLOAT)) _eq = (si_aot_d(_a) == si_aot_d(_b)); "
                           "else if (_a.type == SI_TYPE_BOOL) _eq = (_a.as.b == _b.as.b); "
                           "else if (_a.type == SI_TYPE_STR) _eq = (_a.as.s && _b.as.s && strcmp(_a.as.s, _b.as.s) == 0); "
                           "else _eq = (_a.as.handle == _b.as.handle); "
                           "vm->stack[vm->sp++] = si_val_bool(%s); }\n",
                           op == OP_EQUAL ? "_eq" : "!_eq");
                break;
            case OP_LESS:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = si_val_bool((_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) ? (_a.as.i < _b.as.i) : (si_aot_d(_a) < si_aot_d(_b))); }\n");
                break;
            case OP_LESS_EQUAL:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = si_val_bool((_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) ? (_a.as.i <= _b.as.i) : (si_aot_d(_a) <= si_aot_d(_b))); }\n");
                break;
            case OP_GREATER:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = si_val_bool((_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) ? (_a.as.i > _b.as.i) : (si_aot_d(_a) > si_aot_d(_b))); }\n");
                break;
            case OP_GREATER_EQUAL:
                fprintf(f, "            { SiValue _b = vm->stack[--vm->sp], _a = vm->stack[--vm->sp]; "
                           "vm->stack[vm->sp++] = si_val_bool((_a.type == SI_TYPE_INT && _b.type == SI_TYPE_INT) ? (_a.as.i >= _b.as.i) : (si_aot_d(_a) >= si_aot_d(_b))); }\n");
                break;
            case OP_JUMP: {
                uint16_t off = read_u16_at(chunk->code, ip + 1);
                fprintf(f, "            goto L_%u;\n", next_ip + off);
                break;
            }
            case OP_JUMP_IF_FALSE: {
                uint16_t off = read_u16_at(chunk->code, ip + 1);
                fprintf(f, "            if (!vm->stack[--vm->sp].as.b) goto L_%u;\n", next_ip + off);
                break;
            }
            case OP_LOOP: {
                uint16_t off = read_u16_at(chunk->code, ip + 1);
                fprintf(f, "            if (++loop_budget >= vm->instruction_budget) { "
                           "fprintf(stderr, \"[AOT Runtime] Loop budget exceeded (possible infinite loop without wait).\\n\"); "
                           "vm->state = SI_VM_ERROR; return SI_VM_ERROR; }\n");
                fprintf(f, "            goto L_%u;\n", next_ip - off);
                break;
            }
            case OP_CALL: {
                uint8_t fn_idx = chunk->code[ip + 1];
                uint8_t argc   = chunk->code[ip + 2];
                uint32_t entry = chunk->functions[fn_idx].entry_ip;
                fprintf(f, "            if (vm->frame_count >= SI_FRAMES_MAX) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; }\n");
                fprintf(f, "            vm->frames[vm->frame_count].return_ip = %uU;\n", next_ip);
                fprintf(f, "            vm->frames[vm->frame_count].base_sp = vm->sp - %u;\n", argc);
                fprintf(f, "            vm->frames[vm->frame_count].discard_return = false;\n");
                fprintf(f, "            vm->frame_count++;\n");
                fprintf(f, "            goto L_%u;\n", entry);
                break;
            }
            case OP_RETURN:
                fprintf(f, "            { SiValue _ret = vm->stack[--vm->sp]; "
                           "if (vm->frame_count <= 1) { vm->state = SI_VM_FINISHED; return SI_VM_FINISHED; } "
                           "SiCallFrame _fr = vm->frames[--vm->frame_count]; "
                           "vm->sp = _fr.base_sp; if (!_fr.discard_return) vm->stack[vm->sp++] = _ret; "
                           "ctx->state_pc = _fr.return_ip; break; }\n");
                break;
            case OP_CALL_NATIVE: {
                uint8_t nat_slot = chunk->code[ip + 1];
                uint8_t argc     = chunk->code[ip + 2];
                const char* nname = (nat_slot < chunk->native_count) ? chunk->native_names[nat_slot] : "";
                if (!emit_inline_native(f, nname, argc, next_ip)) {
                    fprintf(f, "            { SiValue* _args = &vm->stack[vm->sp - %u]; "
                               "SiValue _res = vm->bound_natives[%u](vm, %u, _args); "
                               "vm->sp -= %u; vm->stack[vm->sp++] = _res; "
                               "if (vm->state == SI_VM_ERROR) return SI_VM_ERROR; }\n",
                               argc, nat_slot, argc, argc);
                }
                break;
            }
            case OP_NEW_ARRAY: {
                uint8_t sz = chunk->code[ip + 1];
                fprintf(f, "            { if (vm->array_count >= SI_MAX_ARRAYS) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "int32_t _id = vm->array_count++; vm->arrays[_id].length = %u; "
                           "for (int _k = 0; _k < %u; _k++) vm->arrays[_id].items[_k] = si_val_void(); "
                           "vm->stack[vm->sp++] = si_val_array(_id); }\n", sz, sz);
                break;
            }
            case OP_GET_INDEX:
                fprintf(f, "            { SiValue _ix = vm->stack[--vm->sp], _ar = vm->stack[--vm->sp]; "
                           "SiArraySlot* _sl = &vm->arrays[_ar.as.arr_id]; "
                           "if (_ix.as.i < 0 || _ix.as.i >= _sl->length) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "vm->stack[vm->sp++] = _sl->items[_ix.as.i]; }\n");
                break;
            case OP_SET_INDEX:
                fprintf(f, "            { SiValue _vl = vm->stack[--vm->sp], _ix = vm->stack[--vm->sp], _ar = vm->stack[--vm->sp]; "
                           "SiArraySlot* _sl = &vm->arrays[_ar.as.arr_id]; "
                           "if (_ix.as.i < 0 || _ix.as.i >= _sl->length) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "_sl->items[_ix.as.i] = _vl; vm->stack[vm->sp++] = _vl; }\n");
                break;
            case OP_NEW_STRUCT: {
                uint8_t def_idx = chunk->code[ip + 1];
                fprintf(f, "            { if (vm->struct_count >= SI_MAX_STRUCTS) { vm->state = SI_VM_ERROR; return SI_VM_ERROR; } "
                           "int32_t _id = vm->struct_count++; vm->structs[_id].def_idx = %u; "
                           "for (int _k = 0; _k < SI_MAX_STRUCT_FIELDS; _k++) vm->structs[_id].fields[_k] = si_val_void(); "
                           "vm->stack[vm->sp++] = si_val_struct(_id); }\n", def_idx);
                break;
            }
            case OP_HALT:
                fprintf(f, "            vm->state = SI_VM_FINISHED; return SI_VM_FINISHED;\n");
                break;
            default:
                break;
        }

        ip = next_ip;
    }

    fprintf(f, "        default:\n");
    fprintf(f, "            vm->state = SI_VM_FINISHED;\n");
    fprintf(f, "            return SI_VM_FINISHED;\n");
    fprintf(f, "        }\n");
    fprintf(f, "    }\n");
    fprintf(f, "}\n");

    if (emit_standalone_main) {
        fprintf(f, "\nint main(int argc, char** argv) {\n");
        fprintf(f, "    bool no_pause = (argc > 1 && strcmp(argv[1], \"--no-pause\") == 0);\n");
        fprintf(f, "    static SiEngineContext engine;\n");
        fprintf(f, "    static SiAotContext ctx;\n");
        fprintf(f, "    si_engine_init(&engine);\n");
        fprintf(f, "    si_engine_create_entity(&engine, \"Player\", \"jogador\",\n");
        fprintf(f, "                            (SiVec3){ 10.0f, 0.0f, 15.0f },\n");
        fprintf(f, "                            (SiQuat){ 0.0f, 0.0f, 0.0f, 1.0f });\n");
        fprintf(f, "    si_aot_init(&ctx, &engine);\n");
        fprintf(f, "    const float dt = 0.016f;\n");
        fprintf(f, "    SiVMState st = SI_VM_READY;\n");
        fprintf(f, "    while (st != SI_VM_FINISHED && st != SI_VM_ERROR) {\n");
        fprintf(f, "        si_engine_update(&engine, dt);\n");
        fprintf(f, "        st = si_aot_step(&ctx, engine.delta_time);\n");
        fprintf(f, "    }\n");
        fprintf(f, "    if (!no_pause) {\n");
        fprintf(f, "        printf(\"\\nPress ENTER to exit...\");\n");
        fprintf(f, "        fflush(stdout);\n");
        fprintf(f, "        (void)getchar();\n");
        fprintf(f, "    }\n");
        fprintf(f, "    return (st == SI_VM_FINISHED) ? 0 : 1;\n");
        fprintf(f, "}\n");
    }

    free(is_label);
    fclose(f);
    return true;
}
