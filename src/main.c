#include "si_common.h"
#include "si_compiler.h"
#include "si_vm.h"
#include "si_stdlib.h"
#include "si_scheduler.h"
#include "si_events.h"
#include "si_disasm.h"
#include "si_package.h"
#include "si_vfs.h"
#include "si_codegen_c.h"
#include "si_simd.h"
#ifdef SI_ENABLE_ENGINE
#include "engine/core/si_engine_runner.h"
#include "engine/editor/si_edit3d.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool has_extension(const char* path, const char* ext) {
    size_t plen = strlen(path);
    size_t elen = strlen(ext);
    return plen >= elen && strcmp(path + plen - elen, ext) == 0;
}

static void make_bytecode_path(const char* source_path, char* out_buf, size_t out_size) {
    size_t len = strlen(source_path);
    if (len >= 3 && strcmp(source_path + len - 3, ".si") == 0) {
        size_t base_len = len - 3;
        if (base_len + 5 > out_size) base_len = out_size - 5;
        memcpy(out_buf, source_path, base_len);
        memcpy(out_buf + base_len, ".sic", 5);
    } else {
        snprintf(out_buf, out_size, "%s.sic", source_path);
    }
}

/* Extracts "missao.exe" from "examples/missao.si" or "examples\\missao.si" */
static void make_exe_name_from_source(const char* source_path, char* out_buf, size_t out_size) {
    const char* base = source_path;
    for (const char* p = source_path; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }

    size_t len = strlen(base);
    if (len >= 3 && strcmp(base + len - 3, ".si") == 0) {
        len -= 3;
    } else if (len >= 4 && strcmp(base + len - 4, ".sic") == 0) {
        len -= 4;
    }

    if (len + 5 > out_size) len = out_size - 5;
    memcpy(out_buf, base, len);
#ifdef _WIN32
    memcpy(out_buf + len, ".exe", 5);
#else
    out_buf[len] = '\0';
#endif
}

static int run_chunk_headless(SiChunk chunk, bool is_packaged, bool no_pause) {
    static SiEngineContext engine;
    si_engine_init(&engine);

    si_engine_create_entity(&engine, "Player", "jogador",
                            (SiVec3){ 10.0f, 0.0f, 15.0f },
                            (SiQuat){ 0.0f, 0.0f, 0.0f, 1.0f });

    static SiEventBus event_bus;
    si_event_bus_init(&event_bus);

    static SiScheduler scheduler;
    si_scheduler_init(&scheduler, &engine);
    si_scheduler_set_event_bus(&scheduler, &event_bus);

    int slot = si_scheduler_run_chunk(&scheduler, "main", chunk);
    if (slot < 0) {
        si_scheduler_free(&scheduler);
        return 1;
    }

    if (!is_packaged) {
        printf("[SI] Iniciando simulacao de Game Loop a 60 FPS (dt = 0.016s)...\n\n");
    }

    const float raw_dt = 0.016f;
    const uint32_t max_frames = 300;
    uint32_t frame = 0;

    while (scheduler.active_count > 0 && frame < max_frames) {
        frame++;
        si_engine_update(&engine, raw_dt);
        si_event_bus_dispatch(&event_bus, &scheduler);
        si_scheduler_update(&scheduler, engine.delta_time);
    }

    bool had_error = (scheduler.slots[slot].vm.state == SI_VM_ERROR);
    if (!is_packaged) {
        const char* status_str = "RUNNING (limite de demonstracao atingido)";
        if (scheduler.active_count == 0) {
            status_str = had_error ? "ERROR" : "FINISHED";
        }
        printf("\n[SI] Execucao encerrada no frame %u (tempo simulado: %.3fs) - Status: %s\n",
               frame, engine.elapsed_time, status_str);
    } else if (!no_pause) {
        printf("\nPressione ENTER para sair...");
        fflush(stdout);
        (void)getchar();
    }

    si_scheduler_free(&scheduler);
    return had_error ? 1 : 0;
}

static int handle_build_command(int argc, char** argv) {
    const char* input_path = nullptr;
    const char* custom_out = nullptr;
    const char* pack_dir   = nullptr;
    bool console_mode = false;
    bool aot_mode = false;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--console") == 0 || strcmp(argv[i], "-c") == 0) {
            console_mode = true;
        } else if (strcmp(argv[i], "--aot") == 0) {
            aot_mode = true;
        } else if ((strcmp(argv[i], "--pack") == 0 || strcmp(argv[i], "-p") == 0) && i + 1 < argc) {
            pack_dir = argv[++i];
        } else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--out") == 0) && i + 1 < argc) {
            custom_out = argv[++i];
        } else if (!input_path) {
            input_path = argv[i];
        } else if (!custom_out) {
            custom_out = argv[i];
        }
    }

    if (!input_path) {
        fprintf(stderr, "Uso: simple build <arquivo.si> [-o saida.exe] [--pack <pasta_assets>] [--console] [--aot]\n");
        return 1;
    }

    char out_exe[512];
    if (custom_out) {
        snprintf(out_exe, sizeof(out_exe), "%s", custom_out);
    } else {
        make_exe_name_from_source(input_path, out_exe, sizeof(out_exe));
    }

    /* AOT native C11 build: transpile .si -> C11 and compile via GCC -O3 -march=native */
    if (aot_mode) {
        printf("[AOT] Compilando '%s' para C11 (SIMD: %s)...\n", input_path, si_simd_backend_name());
        SiChunk aot_chunk;
        if (!si_compile_file(input_path, &aot_chunk)) {
            fprintf(stderr, "[AOT] Falha na compilacao.\n");
            return 1;
        }

        char temp_c[540];
        snprintf(temp_c, sizeof(temp_c), "%s.aot.c", out_exe);
        bool emitted = si_codegen_emit_c(&aot_chunk, temp_c, input_path, true);
        si_chunk_free(&aot_chunk);
        if (!emitted) return 1;

        char cmd[1536];
        snprintf(cmd, sizeof(cmd),
                 "gcc -std=c23 -O3 -march=native -Iinclude \"%s\" src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_vfs.c src/si_package.c -o \"%s\" -lm",
                 temp_c, out_exe);
        int rc = system(cmd);
        remove(temp_c);
        if (rc != 0) {
            fprintf(stderr, "[AOT] Falha ao compilar codigo C11 gerado com GCC (code %d).\n", rc);
            return 1;
        }
        printf("[AOT] Binario nativo gerado com sucesso: '%s' (-O3 -march=native)\n", out_exe);
        return 0;
    }

    /* 1. Compile the .si (or load it if it is already a .sic) into a temporary file */
    char temp_sic[540];
    snprintf(temp_sic, sizeof(temp_sic), "%s.tmp.sic", out_exe);

    SiChunk compiled_chunk;
    if (has_extension(input_path, ".sic")) {
        if (!si_chunk_load(&compiled_chunk, input_path)) {
            return 1;
        }
    } else {
        printf("[Build] Compilando '%s'...\n", input_path);
        if (!si_compile_file(input_path, &compiled_chunk)) {
            fprintf(stderr, "[Build] Falha na compilacao.\n");
            return 1;
        }
    }

    if (!si_chunk_save(&compiled_chunk, temp_sic)) {
        si_chunk_free(&compiled_chunk);
        return 1;
    }
    si_chunk_free(&compiled_chunk);

    /* 2. Use this unified simple executable as the standalone runtime stub */
    char self_path[1024];
    if (!si_get_self_exe_path(argv[0], self_path, sizeof(self_path))) {
        remove(temp_sic);
        fprintf(stderr, "[Build] Nao foi possivel localizar o executavel atual.\n");
        return 1;
    }

#ifdef SI_ENABLE_ENGINE
    bool window_mode = !console_mode;
#else
    (void)console_mode;
    bool window_mode = false;
#endif
    const char* mode_label = window_mode ? "Janela 2D/3D (Simple Engine)" : "Console";

    /* 3. Package unified simple + bytecode into a single double-click-ready executable */
    bool ok = si_package_build_exe(self_path, temp_sic, out_exe, window_mode);
    remove(temp_sic);

    if (!ok) {
        return 1;
    }

    printf("[Build] Executavel gerado com sucesso: '%s' (modo: %s)\n", out_exe, mode_label);

    /* 4. Optional: pack assets folder into sibling assets.sipak archive */
    if (pack_dir) {
        char pak_out[600];
        const char* last_sep = nullptr;
        for (const char* p = out_exe; *p; p++) {
            if (*p == '/' || *p == '\\') last_sep = p;
        }
        if (last_sep) {
            size_t dir_len = (size_t)(last_sep - out_exe);
            snprintf(pak_out, sizeof(pak_out), "%.*s/assets.sipak", (int)dir_len, out_exe);
        } else {
            snprintf(pak_out, sizeof(pak_out), "assets.sipak");
        }

        /* Derive mount prefix from pack_dir basename (e.g. "assets") */
        const char* prefix = pack_dir;
        size_t plen = strlen(pack_dir);
        while (plen > 0 && (pack_dir[plen - 1] == '/' || pack_dir[plen - 1] == '\\')) plen--;
        for (size_t i = 0; i < plen; i++) {
            if (pack_dir[i] == '/' || pack_dir[i] == '\\') prefix = pack_dir + i + 1;
        }
        char mount_prefix[64];
        size_t mlen = (size_t)((pack_dir + plen) - prefix);
        if (mlen == 0 || mlen >= sizeof(mount_prefix)) {
            snprintf(mount_prefix, sizeof(mount_prefix), "assets");
        } else {
            snprintf(mount_prefix, sizeof(mount_prefix), "%.*s", (int)mlen, prefix);
        }

        uint32_t packed_count = 0;
        if (!si_vfs_pack_dir(pack_dir, mount_prefix, pak_out, &packed_count)) {
            fprintf(stderr, "[Build] Falha ao empacotar '%s' em '%s'.\n", pack_dir, pak_out);
            return 1;
        }
        printf("[Build] Assets empacotados: '%s' (%u arquivos, prefixo '%s/')\n",
               pak_out, packed_count, mount_prefix);
    }

    /* Auto-copy sibling <script>.siscene next to output .exe if present */
    {
        char src_sc[600], dst_sc[600];
        const char* sdot = strrchr(input_path, '.');
        if (sdot && (strcmp(sdot, ".si") == 0 || strcmp(sdot, ".SI") == 0)) {
            snprintf(src_sc, sizeof(src_sc), "%.*s.siscene", (int)(sdot - input_path), input_path);
        } else {
            snprintf(src_sc, sizeof(src_sc), "%s.siscene", input_path);
        }
        FILE* f_in = fopen(src_sc, "rb");
        if (f_in) {
            const char* odot = strrchr(out_exe, '.');
            if (odot && (strcmp(odot, ".exe") == 0 || strcmp(odot, ".EXE") == 0)) {
                snprintf(dst_sc, sizeof(dst_sc), "%.*s.siscene", (int)(odot - out_exe), out_exe);
            } else {
                snprintf(dst_sc, sizeof(dst_sc), "%s.siscene", out_exe);
            }
            if (strcmp(src_sc, dst_sc) != 0) {
                FILE* f_out = fopen(dst_sc, "wb");
                if (f_out) {
                    char cbuf[4096];
                    size_t n = 0;
                    while ((n = fread(cbuf, 1, sizeof(cbuf), f_in)) > 0) {
                        fwrite(cbuf, 1, n, f_out);
                    }
                    fclose(f_out);
                    printf("[Build] Layout 3D copiado: '%s'\n", dst_sc);
                }
            }
            fclose(f_in);
        }
    }

    printf("[Build] Voce ja pode abrir '%s' com dois cliques!\n", out_exe);
    return 0;
}

int main(int argc, char** argv) {
    /* Auto-mount sibling assets.sipak if present (loose files on disk still take priority) */
    si_vfs_auto_mount(argv[0]);

    /* Mode 0: If this executable was generated by 'simple build', run the embedded script */
    SiChunk embedded;
    bool embedded_window = false;
    if (si_package_load_self(argv[0], &embedded, &embedded_window)) {
#ifdef SI_ENABLE_ENGINE
        if (embedded_window) {
            return si_engine_run_window(argv[0], nullptr, &embedded);
        }
#endif
        bool no_pause = (argc > 1 && strcmp(argv[1], "--no-pause") == 0);
        return run_chunk_headless(embedded, true, no_pause);
    }

    /* Mode 1: 'simple build <arquivo.si> [-o saida.exe] [--console] [--aot]' */
    if (argc >= 2 && strcmp(argv[1], "build") == 0) {
        return handle_build_command(argc, argv);
    }

    /* Mode 1.2: 'simple play [arquivo.si]' or 'simple --window [arquivo.si]' */
    if (argc >= 2 && (strcmp(argv[1], "play") == 0 || strcmp(argv[1], "--window") == 0)) {
#ifdef SI_ENABLE_ENGINE
        const char* script_path = (argc >= 3) ? argv[2] : nullptr;
        return si_engine_run_window(argv[0], script_path, nullptr);
#else
        fprintf(stderr, "[SI] Modo janela disponivel apenas em builds com SI_ENABLE_ENGINE.\n");
        return 1;
#endif
    }

    /* Mode 1.3: 'simple edit3d <arquivo.si>' — Interactive 3D Scene Editor */
    if (argc >= 2 && strcmp(argv[1], "edit3d") == 0) {
#ifdef SI_ENABLE_ENGINE
        if (argc < 3) {
            fprintf(stderr, "[Edit3D] Uso: simple edit3d <caminho/arquivo.si>\n");
            return 1;
        }
        return si_engine_run_edit3d(argv[2]);
#else
        fprintf(stderr, "[Edit3D] Editor 3D disponivel apenas em builds com SI_ENABLE_ENGINE.\n");
        return 1;
#endif
    }

    const char* input_path = nullptr;
    const char* custom_out = nullptr;
    bool disasm_mode = false;
    bool emit_c_mode = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--disasm") == 0 || strcmp(argv[i], "-d") == 0) {
            disasm_mode = true;
        } else if (strcmp(argv[i], "--emit-c") == 0) {
            emit_c_mode = true;
        } else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--out") == 0) && i + 1 < argc) {
            custom_out = argv[++i];
        } else if (!input_path) {
            input_path = argv[i];
        } else if (!custom_out) {
            custom_out = argv[i];
        }
    }

    if (!input_path) {
        fprintf(stderr, "Uso:\n");
        fprintf(stderr, "  simple <arquivo.si> [saida.sic] [--disasm]\n");
        fprintf(stderr, "  simple play [arquivo.si]              (abre a janela 2D/3D da Simple Engine)\n");
        fprintf(stderr, "  simple --emit-c <arquivo.si> [-o saida.c]\n");
        fprintf(stderr, "  simple build <arquivo.si> [-o saida.exe] [--pack <pasta>] [--console] [--aot]\n");
        fprintf(stderr, "  simple --disasm <arquivo.sic>\n");
        return 1;
    }

    /* Mode 1.5: Transpile .si directly to C11 source file */
    if (emit_c_mode) {
        SiChunk chunk;
        if (!si_compile_file(input_path, &chunk)) {
            return 1;
        }
        char out_c[512];
        if (custom_out) {
            snprintf(out_c, sizeof(out_c), "%s", custom_out);
        } else {
            const char* base = input_path;
            for (const char* p = input_path; *p; p++) {
                if (*p == '/' || *p == '\\') base = p + 1;
            }
            size_t len = strlen(base);
            if (len >= 3 && strcmp(base + len - 3, ".si") == 0) len -= 3;
            snprintf(out_c, sizeof(out_c), "%.*s.c", (int)len, base);
        }
        bool ok = si_codegen_emit_c(&chunk, out_c, input_path, true);
        si_chunk_free(&chunk);
        if (ok) {
            printf("[AOT] Codigo C11 gerado em '%s' (SIMD: %s)\n", out_c, si_simd_backend_name());
        }
        return ok ? 0 : 1;
    }

    /* Mode 2: Direct inspection of a .sic binary */
    if (has_extension(input_path, ".sic")) {
        SiChunk loaded;
        if (!si_chunk_load(&loaded, input_path)) {
            return 1;
        }
        si_disassemble_chunk(&loaded, input_path);
        si_chunk_free(&loaded);
        return 0;
    }

    char auto_bytecode_path[512];
    const char* bytecode_path = custom_out;
    if (!bytecode_path) {
        make_bytecode_path(input_path, auto_bytecode_path, sizeof(auto_bytecode_path));
        bytecode_path = auto_bytecode_path;
    }

    /* Mode 3: Compile .si -> .sic and run it in the headless simulator */
    printf("[SI] Compilando '%s' -> '%s'...\n", input_path, bytecode_path);
    SiChunk compiled_chunk;
    if (!si_compile_file(input_path, &compiled_chunk)) {
        fprintf(stderr, "[SI] Falha na compilacao.\n");
        return 1;
    }

    if (!si_chunk_save(&compiled_chunk, bytecode_path)) {
        si_chunk_free(&compiled_chunk);
        return 1;
    }
    printf("[SI] Bytecode salvo (%u bytes, %u constantes, %u funcoes, %u structs).\n",
           compiled_chunk.code_count, compiled_chunk.const_count,
           compiled_chunk.function_count, compiled_chunk.struct_count);

    if (disasm_mode) {
        si_disassemble_chunk(&compiled_chunk, bytecode_path);
    }

    si_chunk_free(&compiled_chunk);

    SiChunk runtime_chunk;
    if (!si_chunk_load(&runtime_chunk, bytecode_path)) {
        return 1;
    }

    return run_chunk_headless(runtime_chunk, false, true);
}
