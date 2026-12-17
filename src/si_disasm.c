#include "si_disasm.h"
#include <stdio.h>

static void print_value_repr(SiValue v) {
    switch (v.type) {
        case SI_TYPE_VOID:   printf("void"); break;
        case SI_TYPE_INT:    printf("%lld (int)", (long long)v.as.i); break;
        case SI_TYPE_FLOAT:  printf("%.4f (float)", v.as.f); break;
        case SI_TYPE_BOOL:   printf("%s (bool)", v.as.b ? "true" : "false"); break;
        case SI_TYPE_STR:    printf("\"%s\" (str)", v.as.s ? v.as.s : ""); break;
        case SI_TYPE_VEC2:   printf("vec2(%.2f, %.2f)", v.as.v2.x, v.as.v2.y); break;
        case SI_TYPE_VEC3:   printf("vec3(%.2f, %.2f, %.2f)", v.as.v3.x, v.as.v3.y, v.as.v3.z); break;
        case SI_TYPE_QUAT:   printf("quat(%.2f, %.2f, %.2f, %.2f)",
                                    v.as.q.x, v.as.q.y, v.as.q.z, v.as.q.w); break;
        case SI_TYPE_COLOR:  printf("color(%.2f, %.2f, %.2f, %.2f)",
                                    v.as.c.r, v.as.c.g, v.as.c.b, v.as.c.a); break;
        case SI_TYPE_ENTITY: printf("entity(0x%08X)", v.as.handle); break;
        default:             printf("<%s>", si_type_name(v.type)); break;
    }
}

static const char* field_hint(uint8_t idx) {
    switch (idx) {
        case 0: return "x/r/f0";
        case 1: return "y/g/f1";
        case 2: return "z/b/f2";
        case 3: return "w/a/f3";
        default: return "field";
    }
}

static uint32_t disassemble_instruction(const SiChunk* chunk, uint32_t offset) {
    uint32_t line = chunk->lines ? chunk->lines[offset] : 0;
    printf("%04u [L%-3u] ", offset, line);

    uint8_t op = chunk->code[offset];
    switch (op) {
        case OP_CONST: {
            uint16_t idx = (uint16_t)(((uint16_t)chunk->code[offset + 1] << 8) |
                                      chunk->code[offset + 2]);
            printf("%-20s idx=%-3u -> ", "OP_CONST", idx);
            if (idx < chunk->const_count) print_value_repr(chunk->constants[idx]);
            printf("\n");
            return offset + 3;
        }
        case OP_TRUE:   printf("OP_TRUE\n");  return offset + 1;
        case OP_FALSE:  printf("OP_FALSE\n"); return offset + 1;
        case OP_POP:    printf("OP_POP\n");   return offset + 1;
        case OP_DUP:    printf("OP_DUP\n");   return offset + 1;
        case OP_DUP2:   printf("OP_DUP2\n");  return offset + 1;

        case OP_GET_LOCAL:
            printf("%-20s slot=%u\n", "OP_GET_LOCAL", chunk->code[offset + 1]);
            return offset + 2;
        case OP_SET_LOCAL:
            printf("%-20s slot=%u\n", "OP_SET_LOCAL", chunk->code[offset + 1]);
            return offset + 2;
        case OP_GET_GLOBAL:
            printf("%-20s gslot=%u\n", "OP_GET_GLOBAL", chunk->code[offset + 1]);
            return offset + 2;
        case OP_SET_GLOBAL:
            printf("%-20s gslot=%u\n", "OP_SET_GLOBAL", chunk->code[offset + 1]);
            return offset + 2;

        case OP_GET_FIELD: {
            uint8_t f = chunk->code[offset + 1];
            printf("%-20s .%s (idx=%u)\n", "OP_GET_FIELD", field_hint(f), f);
            return offset + 2;
        }
        case OP_SET_FIELD: {
            uint8_t slot = chunk->code[offset + 1];
            uint8_t f    = chunk->code[offset + 2];
            printf("%-20s slot=%u .%s (idx=%u)\n", "OP_SET_FIELD", slot, field_hint(f), f);
            return offset + 3;
        }
        case OP_SET_GLOBAL_FIELD: {
            uint8_t slot = chunk->code[offset + 1];
            uint8_t f    = chunk->code[offset + 2];
            printf("%-20s gslot=%u .%s (idx=%u)\n", "OP_SET_GLOBAL_FIELD", slot, field_hint(f), f);
            return offset + 3;
        }

        case OP_ADD:           printf("OP_ADD\n");           return offset + 1;
        case OP_SUB:           printf("OP_SUB\n");           return offset + 1;
        case OP_MUL:           printf("OP_MUL\n");           return offset + 1;
        case OP_DIV:           printf("OP_DIV\n");           return offset + 1;
        case OP_NEGATE:        printf("OP_NEGATE\n");        return offset + 1;
        case OP_NOT:           printf("OP_NOT\n");           return offset + 1;
        case OP_EQUAL:         printf("OP_EQUAL\n");         return offset + 1;
        case OP_NOT_EQUAL:     printf("OP_NOT_EQUAL\n");     return offset + 1;
        case OP_LESS:          printf("OP_LESS\n");          return offset + 1;
        case OP_LESS_EQUAL:    printf("OP_LESS_EQUAL\n");    return offset + 1;
        case OP_GREATER:       printf("OP_GREATER\n");       return offset + 1;
        case OP_GREATER_EQUAL: printf("OP_GREATER_EQUAL\n"); return offset + 1;

        case OP_JUMP:
        case OP_JUMP_IF_FALSE: {
            uint16_t jump = (uint16_t)(((uint16_t)chunk->code[offset + 1] << 8) |
                                       chunk->code[offset + 2]);
            uint32_t target = offset + 3 + jump;
            printf("%-20s %04u -> %04u (+%u)\n",
                   op == OP_JUMP ? "OP_JUMP" : "OP_JUMP_IF_FALSE", offset, target, jump);
            return offset + 3;
        }
        case OP_LOOP: {
            uint16_t jump = (uint16_t)(((uint16_t)chunk->code[offset + 1] << 8) |
                                       chunk->code[offset + 2]);
            uint32_t target = offset + 3 - jump;
            printf("%-20s %04u -> %04u (-%u)\n", "OP_LOOP", offset, target, jump);
            return offset + 3;
        }

        case OP_CALL: {
            uint8_t fn_idx = chunk->code[offset + 1];
            uint8_t argc   = chunk->code[offset + 2];
            const char* fn_name = (fn_idx < chunk->function_count)
                                  ? chunk->functions[fn_idx].name : "<desconhecida>";
            printf("%-20s fn[%u] '%s' (argc=%u)\n", "OP_CALL", fn_idx, fn_name, argc);
            return offset + 3;
        }
        case OP_CALL_VIRTUAL: {
            uint8_t mslot = chunk->code[offset + 1];
            uint8_t argc  = chunk->code[offset + 2];
            printf("%-20s vtable[%u] (argc=%u)\n", "OP_CALL_VIRTUAL", mslot, argc);
            return offset + 3;
        }
        case OP_RETURN:
            printf("OP_RETURN\n");
            return offset + 1;

        case OP_CALL_NATIVE: {
            uint8_t nat_idx = chunk->code[offset + 1];
            uint8_t argc    = chunk->code[offset + 2];
            const char* nat_name = (nat_idx < chunk->native_count)
                                   ? chunk->native_names[nat_idx] : "<desconhecida>";
            printf("%-20s nat[%u] '%s' (argc=%u)\n", "OP_CALL_NATIVE", nat_idx, nat_name, argc);
            return offset + 3;
        }

        case OP_NEW_ARRAY:
            printf("%-20s size=%u\n", "OP_NEW_ARRAY", chunk->code[offset + 1]);
            return offset + 2;
        case OP_GET_INDEX:
            printf("OP_GET_INDEX\n");
            return offset + 1;
        case OP_SET_INDEX:
            printf("OP_SET_INDEX\n");
            return offset + 1;

        case OP_NEW_STRUCT: {
            uint8_t def_idx = chunk->code[offset + 1];
            const char* sname = (def_idx < chunk->struct_count)
                                ? chunk->structs[def_idx].name : "<desconhecida>";
            printf("%-20s struct[%u] '%s'\n", "OP_NEW_STRUCT", def_idx, sname);
            return offset + 2;
        }

        case OP_HALT:
            printf("OP_HALT\n");
            return offset + 1;

        default:
            printf("OP_UNKNOWN (0x%02X)\n", op);
            return offset + 1;
    }
}

void si_disassemble_chunk(const SiChunk* chunk, const char* title) {
    if (!chunk) return;

    printf("============================================================\n");
    printf(" DISASSEMBLY: %s\n", title ? title : "SiChunk");
    printf("============================================================\n");

    printf("\n[Constantes: %u]\n", chunk->const_count);
    for (uint32_t i = 0; i < chunk->const_count; i++) {
        printf("  [%02u] ", i);
        print_value_repr(chunk->constants[i]);
        printf("\n");
    }

    printf("\n[Nativas Referenciadas: %u]\n", chunk->native_count);
    for (uint32_t i = 0; i < chunk->native_count; i++) {
        printf("  [%02u] %s\n", i, chunk->native_names[i]);
    }

    printf("\n[Structs Customizadas: %u]\n", chunk->struct_count);
    for (uint32_t i = 0; i < chunk->struct_count; i++) {
        const SiStructDef* sd = &chunk->structs[i];
        printf("  [%02u] struct %s { ", i, sd->name);
        for (uint32_t f = 0; f < sd->field_count; f++) {
            if (f > 0) printf(", ");
            printf("%s %s", si_type_name((SiType)sd->field_types[f]), sd->fields[f]);
        }
        printf(" }\n");
    }

    printf("\n[Funcoes Internas (fn): %u]\n", chunk->function_count);
    for (uint32_t i = 0; i < chunk->function_count; i++) {
        printf("  [%02u] fn %s (arity=%u, ret=%s) -> entry_ip=%04u\n",
               i, chunk->functions[i].name, chunk->functions[i].arity,
               si_type_name((SiType)chunk->functions[i].return_type),
               chunk->functions[i].entry_ip);
    }

    printf("\n[Bytecode: %u bytes]\n", chunk->code_count);
    uint32_t offset = 0;
    while (offset < chunk->code_count) {
        for (uint32_t f = 0; f < chunk->function_count; f++) {
            if (chunk->functions[f].entry_ip == offset) {
                printf("  --- fn %s() ---\n", chunk->functions[f].name);
            }
        }
        offset = disassemble_instruction(chunk, offset);
    }
    printf("============================================================\n");
}
