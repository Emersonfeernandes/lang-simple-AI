#include "si_vm.h"
#include "si_simd.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* ============================================================================
 * Internal VM Helpers (zero dynamic allocation)
 * ============================================================================ */

static void vm_runtime_error(SiVM* vm, const char* fmt, ...) {
    uint32_t line = 0;
    if (vm->chunk && vm->chunk->lines && vm->ip > 0 && vm->ip <= vm->chunk->code_count) {
        line = vm->chunk->lines[vm->ip - 1];
    }

    int prefix_len = snprintf(vm->error_msg, sizeof(vm->error_msg),
                              "[Erro Runtime Linha %u] ", line);
    if (prefix_len < 0) prefix_len = 0;

    if ((size_t)prefix_len < sizeof(vm->error_msg)) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(vm->error_msg + prefix_len,
                  sizeof(vm->error_msg) - (size_t)prefix_len,
                  fmt, args);
        va_end(args);
    }

    vm->state = SI_VM_ERROR;
    fprintf(stderr, "%s\n", vm->error_msg);
}

static inline bool vm_push(SiVM* vm, SiValue v) {
    if (vm->sp >= SI_STACK_MAX) {
        vm_runtime_error(vm, "Stack overflow (limite de %d elementos).", SI_STACK_MAX);
        return false;
    }
    vm->stack[vm->sp++] = v;
    return true;
}

static inline bool vm_pop(SiVM* vm, SiValue* out) {
    if (vm->sp <= 0) {
        vm_runtime_error(vm, "Stack underflow.");
        return false;
    }
    *out = vm->stack[--vm->sp];
    return true;
}

static inline double as_number(SiValue v) {
    return (v.type == SI_TYPE_FLOAT) ? v.as.f : (double)v.as.i;
}

static void value_to_cstr(SiValue v, char* out_buf, size_t buf_size) {
    switch (v.type) {
        case SI_TYPE_STR:
            snprintf(out_buf, buf_size, "%s", v.as.s ? v.as.s : "");
            break;
        case SI_TYPE_INT:
            snprintf(out_buf, buf_size, "%lld", (long long)v.as.i);
            break;
        case SI_TYPE_FLOAT:
            snprintf(out_buf, buf_size, "%.2f", v.as.f);
            break;
        case SI_TYPE_BOOL:
            snprintf(out_buf, buf_size, "%s", v.as.b ? "true" : "false");
            break;
        case SI_TYPE_VEC2:
            snprintf(out_buf, buf_size, "(%.2f, %.2f)", v.as.v2.x, v.as.v2.y);
            break;
        case SI_TYPE_VEC3:
            snprintf(out_buf, buf_size, "(%.2f, %.2f, %.2f)", v.as.v3.x, v.as.v3.y, v.as.v3.z);
            break;
        case SI_TYPE_QUAT:
            snprintf(out_buf, buf_size, "(%.2f, %.2f, %.2f, %.2f)",
                     v.as.q.x, v.as.q.y, v.as.q.z, v.as.q.w);
            break;
        case SI_TYPE_COLOR:
            snprintf(out_buf, buf_size, "rgba(%.2f, %.2f, %.2f, %.2f)",
                     v.as.c.r, v.as.c.g, v.as.c.b, v.as.c.a);
            break;
        case SI_TYPE_ENTITY:
            snprintf(out_buf, buf_size, "entity#0x%08X", v.as.handle);
            break;
        case SI_TYPE_ARRAY:
            snprintf(out_buf, buf_size, "array#%d", v.as.arr_id);
            break;
        case SI_TYPE_STRUCT:
            snprintf(out_buf, buf_size, "struct#%d", v.as.struct_id);
            break;
        default:
            snprintf(out_buf, buf_size, "void");
            break;
    }
}

static bool set_target_field(SiVM* vm, SiValue* target, uint8_t field, SiValue val_item) {
    if (target->type == SI_TYPE_STRUCT) {
        if (target->as.struct_id < 0 || target->as.struct_id >= vm->struct_count ||
            field >= SI_MAX_STRUCT_FIELDS) {
            vm_runtime_error(vm, "Acesso a campo de struct invalido.");
            return false;
        }
        vm->structs[target->as.struct_id].fields[field] = val_item;
        return true;
    }

    float fval = (float)as_number(val_item);
    if (target->type == SI_TYPE_VEC2) {
        if (field == 0) target->as.v2.x = fval;
        else if (field == 1) target->as.v2.y = fval;
        else { vm_runtime_error(vm, "Campo invalido em vec2."); return false; }
        return true;
    }
    if (target->type == SI_TYPE_VEC3) {
        if (field == 0) target->as.v3.x = fval;
        else if (field == 1) target->as.v3.y = fval;
        else if (field == 2) target->as.v3.z = fval;
        else { vm_runtime_error(vm, "Campo invalido em vec3."); return false; }
        return true;
    }
    if (target->type == SI_TYPE_QUAT) {
        if (field == 0) target->as.q.x = fval;
        else if (field == 1) target->as.q.y = fval;
        else if (field == 2) target->as.q.z = fval;
        else if (field == 3) target->as.q.w = fval;
        else { vm_runtime_error(vm, "Campo invalido em quat."); return false; }
        return true;
    }
    if (target->type == SI_TYPE_COLOR) {
        float clamped = fval < 0.0f ? 0.0f : (fval > 1.0f ? 1.0f : fval);
        if (field == 0) target->as.c.r = clamped;
        else if (field == 1) target->as.c.g = clamped;
        else if (field == 2) target->as.c.b = clamped;
        else if (field == 3) target->as.c.a = clamped;
        else { vm_runtime_error(vm, "Campo invalido em color."); return false; }
        return true;
    }

    vm_runtime_error(vm, "Tentativa de modificar campo '.' em tipo '%s'.", si_type_name(target->type));
    return false;
}

/* ============================================================================
 * Pre-Registered Built-in Natives: print() and wait()
 * ============================================================================ */

static SiValue native_print(SiVM* vm, int arg_count, SiValue* args) {
    (void)vm;
    for (int i = 0; i < arg_count; i++) {
        if (i > 0) fputc(' ', stdout);
        switch (args[i].type) {
            case SI_TYPE_INT:
                printf("%lld", (long long)args[i].as.i);
                break;
            case SI_TYPE_FLOAT:
                printf("%g", args[i].as.f);
                break;
            case SI_TYPE_BOOL:
                printf("%s", args[i].as.b ? "true" : "false");
                break;
            case SI_TYPE_STR:
                printf("%s", args[i].as.s ? args[i].as.s : "");
                break;
            case SI_TYPE_VEC2:
                printf("vec2(%g, %g)", args[i].as.v2.x, args[i].as.v2.y);
                break;
            case SI_TYPE_VEC3:
                printf("vec3(%g, %g, %g)", args[i].as.v3.x, args[i].as.v3.y, args[i].as.v3.z);
                break;
            case SI_TYPE_QUAT:
                printf("quat(%g, %g, %g, %g)",
                       args[i].as.q.x, args[i].as.q.y, args[i].as.q.z, args[i].as.q.w);
                break;
            case SI_TYPE_COLOR:
                printf("color(%g, %g, %g, %g)",
                       args[i].as.c.r, args[i].as.c.g, args[i].as.c.b, args[i].as.c.a);
                break;
            case SI_TYPE_ENTITY:
                printf("entity(0x%08X)", args[i].as.handle);
                break;
            case SI_TYPE_CLIP:
                printf("clip(0x%08X)", args[i].as.handle);
                break;
            case SI_TYPE_SCENE:
                printf("scene(0x%08X)", args[i].as.handle);
                break;
            case SI_TYPE_ARRAY:
                printf("array#%d", args[i].as.arr_id);
                break;
            case SI_TYPE_STRUCT:
                printf("struct#%d", args[i].as.struct_id);
                break;
            case SI_TYPE_VOID:
            case SI_TYPE_ANY:
                printf("void");
                break;
        }
    }
    fputc('\n', stdout);
    return si_val_void();
}

static SiValue native_wait(SiVM* vm, int arg_count, SiValue* args) {
    if (arg_count != 1 ||
        (args[0].type != SI_TYPE_INT && args[0].type != SI_TYPE_FLOAT)) {
        vm_runtime_error(vm, "wait() espera exatamente 1 argumento numerico (segundos).");
        return si_val_void();
    }

    float seconds = (float)as_number(args[0]);
    if (seconds < 0.0f) seconds = 0.0f;
    /* wait(0.0) yields for 1 frame; wait(N) pauses for N seconds */
    vm->wait_timer = seconds;
    vm->state = SI_VM_WAITING;
    return si_val_void();
}

/* ============================================================================
 * Public VM API
 * ============================================================================ */

void si_vm_init(SiVM* vm) {
    memset(vm, 0, sizeof(SiVM));
    vm->state = SI_VM_READY;
    vm->instruction_budget = SI_MAX_INSTRUCTIONS_PER_FRAME;

    (void)si_register_native(vm, "print", native_print);
    (void)si_register_native(vm, "wait", native_wait);
}

bool si_register_native(SiVM* vm, const char* name, SiNativeFn fn) {
    if (!vm || !name || !fn) return false;
    size_t len = strlen(name);
    if (len == 0 || len >= SI_NATIVE_NAME_MAX) return false;

    for (uint32_t i = 0; i < vm->native_count; i++) {
        if (strcmp(vm->natives[i].name, name) == 0) {
            vm->natives[i].fn = fn;
            return true;
        }
    }

    if (vm->native_count >= SI_NATIVES_MAX) return false;

    SiNativeEntry* entry = &vm->natives[vm->native_count++];
    memcpy(entry->name, name, len + 1);
    entry->fn = fn;
    return true;
}

bool si_vm_load(SiVM* vm, const SiChunk* chunk) {
    if (!vm || !chunk || !chunk->code || chunk->code_count == 0) {
        return false;
    }

    vm->chunk = chunk;
    vm->ip = 0;
    vm->sp = 0;
    vm->wait_timer = 0.0f;
    vm->array_count = 0;
    vm->struct_count = 0;
    vm->temp_str_cursor = 0;
    vm->error_msg[0] = '\0';
    memset(vm->bound_natives, 0, sizeof(vm->bound_natives));

    /* Frame 0 represents the script's top-level (root) scope */
    vm->frame_count = 1;
    vm->frames[0].return_ip = 0;
    vm->frames[0].base_sp = 0;
    vm->frames[0].discard_return = false;

    for (uint32_t i = 0; i < chunk->native_count; i++) {
        SiNativeFn found = nullptr;
        for (uint32_t j = 0; j < vm->native_count; j++) {
            if (strcmp(chunk->native_names[i], vm->natives[j].name) == 0) {
                found = vm->natives[j].fn;
                break;
            }
        }
        if (!found) {
            snprintf(vm->error_msg, sizeof(vm->error_msg),
                     "[Erro Load] Funcao nativa '%s' nao registrada na VM.",
                     chunk->native_names[i]);
            fprintf(stderr, "%s\n", vm->error_msg);
            vm->state = SI_VM_ERROR;
            return false;
        }
        vm->bound_natives[i] = found;
    }

    vm->state = SI_VM_READY;
    return true;
}

bool si_vm_invoke_callback(SiVM* vm, int func_idx, SiValue payload, bool has_payload) {
    if (!vm || !vm->chunk) return false;
    if (vm->state == SI_VM_FINISHED || vm->state == SI_VM_ERROR) return false;
    if (func_idx < 0 || (uint32_t)func_idx >= vm->chunk->function_count) return false;
    if (vm->frame_count >= SI_FRAMES_MAX) return false;

    const SiFunctionEntry* fn = &vm->chunk->functions[func_idx];
    int32_t base_sp = vm->sp;

    if (fn->arity >= 1) {
        if (!vm_push(vm, has_payload ? payload : si_val_void())) return false;
        for (uint8_t a = 1; a < fn->arity; a++) {
            if (!vm_push(vm, si_val_void())) return false;
        }
    }

    SiCallFrame* frame = &vm->frames[vm->frame_count++];
    frame->return_ip = vm->ip;
    frame->base_sp = base_sp;
    frame->discard_return = true; /* Event callbacks do not push a return value onto caller stack */

    vm->ip = fn->entry_ip;
    vm->wait_timer = 0.0f;
    vm->state = SI_VM_RUNNING;
    return true;
}

/* ============================================================================
 * Main Execution Loop (Stack-Based VM v0.2 Dispatch)
 * ZERO malloc, O(1) Call Stack, pre-allocated Arrays/Structs/Strings.
 * ============================================================================ */

#define READ_BYTE()  (code[vm->ip++])
#define READ_U16()   (vm->ip += 2, (uint16_t)(((uint16_t)code[vm->ip - 2] << 8) | code[vm->ip - 1]))

SiVMState si_vm_step(SiVM* vm, float delta_time) {
    if (!vm || !vm->chunk) return SI_VM_ERROR;
    if (vm->state == SI_VM_FINISHED || vm->state == SI_VM_ERROR) {
        return vm->state;
    }

    if (vm->state == SI_VM_WAITING) {
        vm->wait_timer -= delta_time;
        if (vm->wait_timer > 0.0f) {
            return SI_VM_WAITING;
        }
        vm->wait_timer = 0.0f;
        vm->state = SI_VM_RUNNING;
    } else {
        vm->state = SI_VM_RUNNING;
    }

    const uint8_t* code = vm->chunk->code;
    const uint32_t code_count = vm->chunk->code_count;
    const SiValue* constants = vm->chunk->constants;
    uint32_t instructions_executed = 0;

    while (vm->ip < code_count) {
        if (instructions_executed >= vm->instruction_budget) {
            vm_runtime_error(vm,
                "Orcamento de %u instrucoes por frame excedido (possivel loop infinito sem wait).",
                vm->instruction_budget);
            return SI_VM_ERROR;
        }
        instructions_executed++;

        uint8_t op = READ_BYTE();
        switch (op) {
            case OP_CONST: {
                uint16_t idx = READ_U16();
                if (!vm_push(vm, constants[idx])) return SI_VM_ERROR;
                break;
            }

            case OP_TRUE:
                if (!vm_push(vm, si_val_bool(true))) return SI_VM_ERROR;
                break;

            case OP_FALSE:
                if (!vm_push(vm, si_val_bool(false))) return SI_VM_ERROR;
                break;

            case OP_POP: {
                SiValue discard;
                if (!vm_pop(vm, &discard)) return SI_VM_ERROR;
                break;
            }

            case OP_DUP: {
                if (vm->sp < 1) {
                    vm_runtime_error(vm, "Stack underflow em OP_DUP.");
                    return SI_VM_ERROR;
                }
                if (!vm_push(vm, vm->stack[vm->sp - 1])) return SI_VM_ERROR;
                break;
            }

            case OP_DUP2: {
                if (vm->sp < 2) {
                    vm_runtime_error(vm, "Stack underflow em OP_DUP2.");
                    return SI_VM_ERROR;
                }
                SiValue a = vm->stack[vm->sp - 2];
                SiValue b = vm->stack[vm->sp - 1];
                if (!vm_push(vm, a) || !vm_push(vm, b)) return SI_VM_ERROR;
                break;
            }

            case OP_GET_LOCAL: {
                uint8_t slot = READ_BYTE();
                int32_t base = vm->frames[vm->frame_count - 1].base_sp;
                if (!vm_push(vm, vm->stack[base + slot])) return SI_VM_ERROR;
                break;
            }

            case OP_SET_LOCAL: {
                uint8_t slot = READ_BYTE();
                if (vm->sp <= 0) {
                    vm_runtime_error(vm, "Stack underflow em OP_SET_LOCAL.");
                    return SI_VM_ERROR;
                }
                int32_t base = vm->frames[vm->frame_count - 1].base_sp;
                vm->stack[base + slot] = vm->stack[vm->sp - 1];
                break;
            }

            case OP_GET_GLOBAL: {
                uint8_t slot = READ_BYTE();
                if (!vm_push(vm, vm->stack[slot])) return SI_VM_ERROR;
                break;
            }

            case OP_SET_GLOBAL: {
                uint8_t slot = READ_BYTE();
                if (vm->sp <= 0) {
                    vm_runtime_error(vm, "Stack underflow em OP_SET_GLOBAL.");
                    return SI_VM_ERROR;
                }
                vm->stack[slot] = vm->stack[vm->sp - 1];
                break;
            }

            case OP_GET_FIELD: {
                uint8_t field = READ_BYTE();
                SiValue target;
                if (!vm_pop(vm, &target)) return SI_VM_ERROR;

                if (target.type == SI_TYPE_STRUCT) {
                    if (target.as.struct_id < 0 || target.as.struct_id >= vm->struct_count ||
                        field >= SI_MAX_STRUCT_FIELDS) {
                        vm_runtime_error(vm, "Leitura de campo de struct invalida.");
                        return SI_VM_ERROR;
                    }
                    if (!vm_push(vm, vm->structs[target.as.struct_id].fields[field])) {
                        return SI_VM_ERROR;
                    }
                    break;
                }

                float res = 0.0f;
                if (target.type == SI_TYPE_VEC2) {
                    res = (field == 0) ? target.as.v2.x : target.as.v2.y;
                } else if (target.type == SI_TYPE_VEC3) {
                    res = (field == 0) ? target.as.v3.x : (field == 1 ? target.as.v3.y : target.as.v3.z);
                } else if (target.type == SI_TYPE_QUAT) {
                    res = (field == 0) ? target.as.q.x : (field == 1 ? target.as.q.y : (field == 2 ? target.as.q.z : target.as.q.w));
                } else if (target.type == SI_TYPE_COLOR) {
                    res = (field == 0) ? target.as.c.r : (field == 1 ? target.as.c.g : (field == 2 ? target.as.c.b : target.as.c.a));
                } else {
                    vm_runtime_error(vm, "Tentativa de ler campo '.' em tipo '%s'.", si_type_name(target.type));
                    return SI_VM_ERROR;
                }

                if (!vm_push(vm, si_val_float(res))) return SI_VM_ERROR;
                break;
            }

            case OP_SET_FIELD: {
                uint8_t slot  = READ_BYTE();
                uint8_t field = READ_BYTE();
                if (vm->sp <= 0) {
                    vm_runtime_error(vm, "Stack underflow em OP_SET_FIELD.");
                    return SI_VM_ERROR;
                }
                int32_t base = vm->frames[vm->frame_count - 1].base_sp;
                if (!set_target_field(vm, &vm->stack[base + slot], field, vm->stack[vm->sp - 1])) {
                    return SI_VM_ERROR;
                }
                break;
            }

            case OP_SET_GLOBAL_FIELD: {
                uint8_t slot  = READ_BYTE();
                uint8_t field = READ_BYTE();
                if (vm->sp <= 0) {
                    vm_runtime_error(vm, "Stack underflow em OP_SET_GLOBAL_FIELD.");
                    return SI_VM_ERROR;
                }
                if (!set_target_field(vm, &vm->stack[slot], field, vm->stack[vm->sp - 1])) {
                    return SI_VM_ERROR;
                }
                break;
            }

            case OP_ADD: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                if (a.type == SI_TYPE_STR || b.type == SI_TYPE_STR) {
                    char buf_a[128], buf_b[128];
                    value_to_cstr(a, buf_a, sizeof(buf_a));
                    value_to_cstr(b, buf_b, sizeof(buf_b));

                    char* dest = vm->temp_strings[vm->temp_str_cursor];
                    vm->temp_str_cursor = (vm->temp_str_cursor + 1) % SI_TEMP_STR_SLOTS;
                    snprintf(dest, SI_TEMP_STR_LEN, "%s%s", buf_a, buf_b);

                    if (!vm_push(vm, si_val_str(dest))) return SI_VM_ERROR;
                } else if (a.type == SI_TYPE_VEC3 && b.type == SI_TYPE_VEC3) {
                    SiVec3 r = si_simd_vec3_add(a.as.v3, b.as.v3);
                    if (!vm_push(vm, si_val_vec3(r.x, r.y, r.z))) return SI_VM_ERROR;
                } else if (a.type == SI_TYPE_VEC2 && b.type == SI_TYPE_VEC2) {
                    if (!vm_push(vm, si_val_vec2(a.as.v2.x + b.as.v2.x,
                                                 a.as.v2.y + b.as.v2.y))) return SI_VM_ERROR;
                } else if (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT) {
                    if (!vm_push(vm, si_val_int(a.as.i + b.as.i))) return SI_VM_ERROR;
                } else {
                    if (!vm_push(vm, si_val_float(as_number(a) + as_number(b)))) return SI_VM_ERROR;
                }
                break;
            }

            case OP_SUB: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                if (a.type == SI_TYPE_VEC3 && b.type == SI_TYPE_VEC3) {
                    SiVec3 r = si_simd_vec3_sub(a.as.v3, b.as.v3);
                    if (!vm_push(vm, si_val_vec3(r.x, r.y, r.z))) return SI_VM_ERROR;
                } else if (a.type == SI_TYPE_VEC2 && b.type == SI_TYPE_VEC2) {
                    if (!vm_push(vm, si_val_vec2(a.as.v2.x - b.as.v2.x,
                                                 a.as.v2.y - b.as.v2.y))) return SI_VM_ERROR;
                } else if (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT) {
                    if (!vm_push(vm, si_val_int(a.as.i - b.as.i))) return SI_VM_ERROR;
                } else {
                    if (!vm_push(vm, si_val_float(as_number(a) - as_number(b)))) return SI_VM_ERROR;
                }
                break;
            }

            case OP_MUL: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                if (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT) {
                    if (!vm_push(vm, si_val_int(a.as.i * b.as.i))) return SI_VM_ERROR;
                } else {
                    if (!vm_push(vm, si_val_float(as_number(a) * as_number(b)))) return SI_VM_ERROR;
                }
                break;
            }

            case OP_DIV: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                if (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT) {
                    if (b.as.i == 0) {
                        vm_runtime_error(vm, "Divisao inteira por zero.");
                        return SI_VM_ERROR;
                    }
                    if (!vm_push(vm, si_val_int(a.as.i / b.as.i))) return SI_VM_ERROR;
                } else {
                    double denom = as_number(b);
                    if (denom == 0.0) {
                        vm_runtime_error(vm, "Divisao por zero.");
                        return SI_VM_ERROR;
                    }
                    if (!vm_push(vm, si_val_float(as_number(a) / denom))) return SI_VM_ERROR;
                }
                break;
            }

            case OP_NEGATE: {
                SiValue a;
                if (!vm_pop(vm, &a)) return SI_VM_ERROR;
                if (a.type == SI_TYPE_INT) {
                    if (!vm_push(vm, si_val_int(-a.as.i))) return SI_VM_ERROR;
                } else {
                    if (!vm_push(vm, si_val_float(-a.as.f))) return SI_VM_ERROR;
                }
                break;
            }

            case OP_NOT: {
                SiValue a;
                if (!vm_pop(vm, &a)) return SI_VM_ERROR;
                if (!vm_push(vm, si_val_bool(!a.as.b))) return SI_VM_ERROR;
                break;
            }

            case OP_EQUAL:
            case OP_NOT_EQUAL: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                bool eq = false;
                if (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT) {
                    eq = (a.as.i == b.as.i);
                } else if ((a.type == SI_TYPE_INT || a.type == SI_TYPE_FLOAT) &&
                           (b.type == SI_TYPE_INT || b.type == SI_TYPE_FLOAT)) {
                    eq = (as_number(a) == as_number(b));
                } else if (a.type == SI_TYPE_BOOL && b.type == SI_TYPE_BOOL) {
                    eq = (a.as.b == b.as.b);
                } else if (a.type == SI_TYPE_STR && b.type == SI_TYPE_STR) {
                    eq = (a.as.s && b.as.s && strcmp(a.as.s, b.as.s) == 0);
                } else if (a.type == SI_TYPE_VEC2 && b.type == SI_TYPE_VEC2) {
                    eq = (a.as.v2.x == b.as.v2.x && a.as.v2.y == b.as.v2.y);
                } else if (a.type == SI_TYPE_VEC3 && b.type == SI_TYPE_VEC3) {
                    eq = (a.as.v3.x == b.as.v3.x && a.as.v3.y == b.as.v3.y && a.as.v3.z == b.as.v3.z);
                } else if (a.type == SI_TYPE_QUAT && b.type == SI_TYPE_QUAT) {
                    eq = (a.as.q.x == b.as.q.x && a.as.q.y == b.as.q.y &&
                          a.as.q.z == b.as.q.z && a.as.q.w == b.as.q.w);
                } else if (a.type == SI_TYPE_COLOR && b.type == SI_TYPE_COLOR) {
                    eq = (a.as.c.r == b.as.c.r && a.as.c.g == b.as.c.g &&
                          a.as.c.b == b.as.c.b && a.as.c.a == b.as.c.a);
                } else if ((a.type == SI_TYPE_ENTITY || a.type == SI_TYPE_CLIP || a.type == SI_TYPE_SCENE) &&
                           a.type == b.type) {
                    eq = (a.as.handle == b.as.handle);
                } else if (a.type == SI_TYPE_STRUCT && b.type == SI_TYPE_STRUCT) {
                    eq = (a.as.struct_id == b.as.struct_id);
                } else if (a.type == SI_TYPE_ARRAY && b.type == SI_TYPE_ARRAY) {
                    eq = (a.as.arr_id == b.as.arr_id);
                }
                if (!vm_push(vm, si_val_bool(op == OP_EQUAL ? eq : !eq))) return SI_VM_ERROR;
                break;
            }

            case OP_LESS: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                bool res = (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT)
                           ? (a.as.i < b.as.i)
                           : (as_number(a) < as_number(b));
                if (!vm_push(vm, si_val_bool(res))) return SI_VM_ERROR;
                break;
            }

            case OP_LESS_EQUAL: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                bool res = (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT)
                           ? (a.as.i <= b.as.i)
                           : (as_number(a) <= as_number(b));
                if (!vm_push(vm, si_val_bool(res))) return SI_VM_ERROR;
                break;
            }

            case OP_GREATER: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                bool res = (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT)
                           ? (a.as.i > b.as.i)
                           : (as_number(a) > as_number(b));
                if (!vm_push(vm, si_val_bool(res))) return SI_VM_ERROR;
                break;
            }

            case OP_GREATER_EQUAL: {
                SiValue b, a;
                if (!vm_pop(vm, &b) || !vm_pop(vm, &a)) return SI_VM_ERROR;
                bool res = (a.type == SI_TYPE_INT && b.type == SI_TYPE_INT)
                           ? (a.as.i >= b.as.i)
                           : (as_number(a) >= as_number(b));
                if (!vm_push(vm, si_val_bool(res))) return SI_VM_ERROR;
                break;
            }

            case OP_JUMP: {
                uint16_t offset = READ_U16();
                vm->ip += offset;
                break;
            }

            case OP_JUMP_IF_FALSE: {
                uint16_t offset = READ_U16();
                SiValue cond;
                if (!vm_pop(vm, &cond)) return SI_VM_ERROR;
                if (!cond.as.b) {
                    vm->ip += offset;
                }
                break;
            }

            case OP_LOOP: {
                uint16_t offset = READ_U16();
                vm->ip -= offset;
                break;
            }

            case OP_CALL_VIRTUAL: {
                uint8_t method_slot = READ_BYTE();
                uint8_t argc        = READ_BYTE();

                if (vm->frame_count >= SI_FRAMES_MAX) {
                    vm_runtime_error(vm, "Call stack overflow (limite de %d frames).", SI_FRAMES_MAX);
                    return SI_VM_ERROR;
                }
                if (argc < 1 || vm->sp < (int32_t)argc) {
                    vm_runtime_error(vm, "Stack underflow em OP_CALL_VIRTUAL.");
                    return SI_VM_ERROR;
                }

                SiValue recv = vm->stack[vm->sp - (int32_t)argc];
                if (recv.type != SI_TYPE_STRUCT || recv.as.struct_id < 0 ||
                    recv.as.struct_id >= vm->struct_count) {
                    vm_runtime_error(vm, "Receptor invalido em chamada virtual (objeto nulo ou invalido).");
                    return SI_VM_ERROR;
                }

                uint8_t def_idx = vm->structs[recv.as.struct_id].def_idx;
                if (def_idx >= vm->chunk->struct_count ||
                    method_slot >= vm->chunk->structs[def_idx].method_count) {
                    vm_runtime_error(vm, "Slot de vtable invalido (%u) para classe #%u.",
                                     method_slot, def_idx);
                    return SI_VM_ERROR;
                }

                int16_t func_idx = vm->chunk->structs[def_idx].vtable[method_slot];
                if (func_idx < 0 || (uint32_t)func_idx >= vm->chunk->function_count) {
                    vm_runtime_error(vm, "Metodo virtual nao implementado no slot %u.", method_slot);
                    return SI_VM_ERROR;
                }

                const SiFunctionEntry* fn = &vm->chunk->functions[func_idx];
                SiCallFrame* frame = &vm->frames[vm->frame_count++];
                frame->return_ip = vm->ip;
                frame->base_sp = vm->sp - (int32_t)argc;
                frame->discard_return = false;
                vm->ip = fn->entry_ip;
                break;
            }

            case OP_CALL: {
                uint8_t func_idx = READ_BYTE();
                uint8_t argc     = READ_BYTE();

                if (vm->frame_count >= SI_FRAMES_MAX) {
                    vm_runtime_error(vm, "Call stack overflow (limite de %d frames).", SI_FRAMES_MAX);
                    return SI_VM_ERROR;
                }
                if (func_idx >= vm->chunk->function_count) {
                    vm_runtime_error(vm, "Indice de funcao invalido: %u.", func_idx);
                    return SI_VM_ERROR;
                }

                const SiFunctionEntry* fn = &vm->chunk->functions[func_idx];
                SiCallFrame* frame = &vm->frames[vm->frame_count++];
                frame->return_ip = vm->ip;
                frame->base_sp = vm->sp - (int32_t)argc;
                frame->discard_return = false;

                vm->ip = fn->entry_ip;
                break;
            }

            case OP_RETURN: {
                SiValue result;
                if (!vm_pop(vm, &result)) return SI_VM_ERROR;

                if (vm->frame_count <= 1) {
                    vm->state = SI_VM_FINISHED;
                    return SI_VM_FINISHED;
                }

                SiCallFrame finished_frame = vm->frames[--vm->frame_count];
                vm->sp = finished_frame.base_sp;
                if (!finished_frame.discard_return) {
                    if (!vm_push(vm, result)) return SI_VM_ERROR;
                }
                vm->ip = finished_frame.return_ip;
                break;
            }

            case OP_CALL_NATIVE: {
                uint8_t native_slot = READ_BYTE();
                uint8_t arg_count   = READ_BYTE();

                if (vm->sp < (int32_t)arg_count) {
                    vm_runtime_error(vm, "Argumentos insuficientes na pilha para funcao nativa.");
                    return SI_VM_ERROR;
                }

                SiValue* args = &vm->stack[vm->sp - arg_count];
                SiNativeFn fn = vm->bound_natives[native_slot];
                SiValue result = fn(vm, (int)arg_count, args);

                vm->sp -= arg_count;
                if (!vm_push(vm, result)) return SI_VM_ERROR;

                if (vm->state == SI_VM_WAITING || vm->state == SI_VM_ERROR) {
                    return vm->state;
                }
                break;
            }

            case OP_NEW_ARRAY: {
                uint8_t size = READ_BYTE();
                if (vm->array_count >= SI_MAX_ARRAYS) {
                    vm_runtime_error(vm, "Limite maximo de arrays por script atingido (%d).", SI_MAX_ARRAYS);
                    return SI_VM_ERROR;
                }
                int32_t arr_id = vm->array_count++;
                SiArraySlot* slot = &vm->arrays[arr_id];
                slot->length = (int)size;
                for (int i = 0; i < slot->length; i++) {
                    slot->items[i] = si_val_void();
                }
                if (!vm_push(vm, si_val_array(arr_id))) return SI_VM_ERROR;
                break;
            }

            case OP_GET_INDEX: {
                SiValue idx_val, arr_val;
                if (!vm_pop(vm, &idx_val) || !vm_pop(vm, &arr_val)) return SI_VM_ERROR;
                if (arr_val.type != SI_TYPE_ARRAY || idx_val.type != SI_TYPE_INT) {
                    vm_runtime_error(vm, "Indexacao invalida (esperado array[int]).");
                    return SI_VM_ERROR;
                }
                SiArraySlot* slot = &vm->arrays[arr_val.as.arr_id];
                int64_t idx = idx_val.as.i;
                if (idx < 0 || idx >= slot->length) {
                    vm_runtime_error(vm, "Out of Bounds: indice %lld fora do limite [0..%d].",
                                     (long long)idx, slot->length - 1);
                    return SI_VM_ERROR;
                }
                if (!vm_push(vm, slot->items[idx])) return SI_VM_ERROR;
                break;
            }

            case OP_SET_INDEX: {
                SiValue val, idx_val, arr_val;
                if (!vm_pop(vm, &val) || !vm_pop(vm, &idx_val) || !vm_pop(vm, &arr_val)) {
                    return SI_VM_ERROR;
                }
                if (arr_val.type != SI_TYPE_ARRAY || idx_val.type != SI_TYPE_INT) {
                    vm_runtime_error(vm, "Atribuicao indexada invalida.");
                    return SI_VM_ERROR;
                }
                SiArraySlot* slot = &vm->arrays[arr_val.as.arr_id];
                int64_t idx = idx_val.as.i;
                if (idx < 0 || idx >= slot->length) {
                    vm_runtime_error(vm, "Out of Bounds: indice %lld fora do limite [0..%d].",
                                     (long long)idx, slot->length - 1);
                    return SI_VM_ERROR;
                }
                slot->items[idx] = val;
                if (!vm_push(vm, val)) return SI_VM_ERROR;
                break;
            }

            case OP_NEW_STRUCT: {
                uint8_t def_idx = READ_BYTE();
                if (vm->struct_count >= SI_MAX_STRUCTS) {
                    vm_runtime_error(vm, "Limite maximo de instancias struct atingido (%d).", SI_MAX_STRUCTS);
                    return SI_VM_ERROR;
                }
                int32_t id = vm->struct_count++;
                SiStructSlot* inst = &vm->structs[id];
                inst->def_idx = def_idx;
                for (int i = 0; i < SI_MAX_STRUCT_FIELDS; i++) {
                    inst->fields[i] = si_val_void();
                }
                if (!vm_push(vm, si_val_struct(id))) return SI_VM_ERROR;
                break;
            }

            case OP_HALT:
                vm->state = SI_VM_FINISHED;
                return SI_VM_FINISHED;

            default:
                vm_runtime_error(vm, "Opcode desconhecido: 0x%02X.", op);
                return SI_VM_ERROR;
        }
    }

    vm->state = SI_VM_FINISHED;
    return SI_VM_FINISHED;
}

#undef READ_BYTE
#undef READ_U16
