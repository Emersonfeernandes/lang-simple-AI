#include "si_package.h"
#include "si_compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

typedef struct {
    uint64_t payload_size;
    uint32_t magic;
    uint32_t version;
} SiBundleFooter;

bool si_get_self_exe_path(const char* argv0, char* out_buf, size_t out_size) {
    if (!out_buf || out_size == 0) return false;
#ifdef _WIN32
    DWORD len = GetModuleFileNameA(nullptr, out_buf, (DWORD)out_size);
    if (len > 0 && len < (DWORD)out_size) {
        return true;
    }
#endif
    if (argv0 && argv0[0] != '\0') {
        snprintf(out_buf, out_size, "%s", argv0);
        return true;
    }
    return false;
}

static bool copy_bytes(FILE* src, FILE* dst, size_t total_bytes) {
    uint8_t buf[16384];
    size_t remaining = total_bytes;
    while (remaining > 0) {
        size_t chunk = remaining < sizeof(buf) ? remaining : sizeof(buf);
        size_t n = fread(buf, 1, chunk, src);
        if (n == 0) return false;
        if (fwrite(buf, 1, n, dst) != n) return false;
        remaining -= n;
    }
    return true;
}

bool si_package_build_exe(const char* stub_exe_path, const char* sic_path,
                          const char* out_exe_path, bool window_mode) {
    FILE* fstub = fopen(stub_exe_path, "rb");
    if (!fstub) {
        fprintf(stderr, "[Build] Nao foi possivel abrir o runtime base '%s'.\n", stub_exe_path);
        return false;
    }

    FILE* fsic = fopen(sic_path, "rb");
    if (!fsic) {
        fclose(fstub);
        fprintf(stderr, "[Build] Nao foi possivel abrir o bytecode '%s'.\n", sic_path);
        return false;
    }

    if (fseek(fstub, 0, SEEK_END) != 0) goto fail_inputs;
    long stub_size = ftell(fstub);
    if (stub_size <= 0) goto fail_inputs;
    rewind(fstub);

    if (fseek(fsic, 0, SEEK_END) != 0) goto fail_inputs;
    long sic_size = ftell(fsic);
    if (sic_size <= 0) goto fail_inputs;
    rewind(fsic);

    FILE* fout = fopen(out_exe_path, "wb");
    if (!fout) {
        fprintf(stderr, "[Build] Nao foi possivel criar o executavel '%s'.\n", out_exe_path);
        goto fail_inputs;
    }

    bool ok = copy_bytes(fstub, fout, (size_t)stub_size) &&
              copy_bytes(fsic, fout, (size_t)sic_size);

    if (ok) {
        SiBundleFooter footer;
        footer.payload_size = (uint64_t)sic_size;
        footer.magic        = SI_BUNDLE_MAGIC;
        footer.version      = window_mode ? SI_BUNDLE_VERSION_WINDOW : SI_BUNDLE_VERSION_CONSOLE;
        ok = (fwrite(&footer, sizeof(footer), 1, fout) == 1);
    }

    fclose(fout);
    fclose(fsic);
    fclose(fstub);
    return ok;

fail_inputs:
    fclose(fsic);
    fclose(fstub);
    return false;
}

bool si_package_load_self(const char* argv0, SiChunk* out_chunk, bool* out_window_mode) {
    if (out_window_mode) *out_window_mode = false;
    char self_path[1024];
    if (!si_get_self_exe_path(argv0, self_path, sizeof(self_path))) {
        return false;
    }

    FILE* f = fopen(self_path, "rb");
    if (!f) return false;

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long total_size = ftell(f);
    if (total_size < (long)sizeof(SiBundleFooter)) { fclose(f); return false; }

    if (fseek(f, total_size - (long)sizeof(SiBundleFooter), SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    SiBundleFooter footer;
    if (fread(&footer, sizeof(footer), 1, f) != 1) { fclose(f); return false; }

    if (footer.magic != SI_BUNDLE_MAGIC ||
        (footer.version != SI_BUNDLE_VERSION_CONSOLE && footer.version != SI_BUNDLE_VERSION_WINDOW)) {
        fclose(f);
        return false;
    }
    if (out_window_mode) {
        *out_window_mode = (footer.version == SI_BUNDLE_VERSION_WINDOW);
    }

    if (footer.payload_size == 0 ||
        footer.payload_size > (uint64_t)(total_size - (long)sizeof(SiBundleFooter))) {
        fclose(f);
        return false;
    }

    long payload_offset = total_size - (long)sizeof(SiBundleFooter) - (long)footer.payload_size;
    if (fseek(f, payload_offset, SEEK_SET) != 0) { fclose(f); return false; }

    uint8_t* buf = (uint8_t*)malloc((size_t)footer.payload_size);
    if (!buf) { fclose(f); return false; }

    size_t read_bytes = fread(buf, 1, (size_t)footer.payload_size, f);
    fclose(f);

    bool ok = (read_bytes == (size_t)footer.payload_size) &&
              si_chunk_load_memory(out_chunk, buf, read_bytes);
    free(buf);
    return ok;
}
