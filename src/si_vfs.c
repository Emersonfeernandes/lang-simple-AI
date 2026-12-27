#include "si_vfs.h"
#include "si_package.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

/* ============================================================================
 * Static Mounted Archive State (Zero Malloc in TOC)
 * ============================================================================ */

static bool       g_vfs_mounted = false;
static char       g_vfs_pak_path[512];
static SiPakEntry g_vfs_entries[SI_PAK_MAX_FILES];
static uint32_t   g_vfs_count = 0;

static void normalize_rel_path(const char* src, char* dst, size_t cap) {
    if (!src || cap == 0) return;
    while (src[0] == '.' && (src[1] == '/' || src[1] == '\\')) {
        src += 2;
    }
    while (*src == '/' || *src == '\\') {
        src++;
    }
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < cap; i++) {
        char c = src[i];
        if (c == '\\') c = '/';
        dst[j++] = c;
    }
    dst[j] = '\0';
}

/* ============================================================================
 * Recursive Directory Collector (for --pack)
 * ============================================================================ */

typedef struct {
    char disk_path[512];
    char pak_path[SI_PAK_PATH_MAX];
    uint64_t size;
} PackItem;

typedef struct {
    PackItem* items;
    uint32_t  count;
    uint32_t  cap;
} PackList;

static bool pack_list_add(PackList* list, const char* disk_path, const char* pak_path, uint64_t size) {
    if (list->count >= SI_PAK_MAX_FILES) {
        fprintf(stderr, "[VFS] Warning: SI_PAK_MAX_FILES (%d) reached, skipping '%s'.\n",
                SI_PAK_MAX_FILES, pak_path);
        return true;
    }
    if (list->count >= list->cap) {
        uint32_t ncap = list->cap < 64 ? 64 : list->cap * 2;
        if (ncap > SI_PAK_MAX_FILES) ncap = SI_PAK_MAX_FILES;
        PackItem* nitems = (PackItem*)realloc(list->items, (size_t)ncap * sizeof(PackItem));
        if (!nitems) return false;
        list->items = nitems;
        list->cap = ncap;
    }
    PackItem* it = &list->items[list->count++];
    snprintf(it->disk_path, sizeof(it->disk_path), "%.*s", (int)(sizeof(it->disk_path) - 1), disk_path);
    normalize_rel_path(pak_path, it->pak_path, sizeof(it->pak_path));
    it->size = size;
    return true;
}

static bool collect_dir_recursive(PackList* list, const char* disk_dir, const char* pak_prefix) {
#ifdef _WIN32
    char pattern[600];
    snprintf(pattern, sizeof(pattern), "%s\\*", disk_dir);

    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) {
            continue;
        }
        char child_disk[600];
        char child_pak[SI_PAK_PATH_MAX];
        snprintf(child_disk, sizeof(child_disk), "%s\\%s", disk_dir, fd.cFileName);
        if (pak_prefix && pak_prefix[0]) {
            snprintf(child_pak, sizeof(child_pak), "%.*s/%.*s",
                     60, pak_prefix, 60, fd.cFileName);
        } else {
            snprintf(child_pak, sizeof(child_pak), "%.*s", SI_PAK_PATH_MAX - 1, fd.cFileName);
        }

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!collect_dir_recursive(list, child_disk, child_pak)) {
                FindClose(h);
                return false;
            }
        } else {
            uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
            if (!pack_list_add(list, child_disk, child_pak, fsz)) {
                FindClose(h);
                return false;
            }
        }
    } while (FindNextFileA(h, &fd));

    FindClose(h);
    return true;
#else
    DIR* dir = opendir(disk_dir);
    if (!dir) return false;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char child_disk[600];
        char child_pak[SI_PAK_PATH_MAX];
        snprintf(child_disk, sizeof(child_disk), "%s/%s", disk_dir, ent->d_name);
        if (pak_prefix && pak_prefix[0]) {
            snprintf(child_pak, sizeof(child_pak), "%.*s/%.*s",
                     60, pak_prefix, 60, ent->d_name);
        } else {
            snprintf(child_pak, sizeof(child_pak), "%.*s", SI_PAK_PATH_MAX - 1, ent->d_name);
        }

        struct stat st;
        if (stat(child_disk, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (!collect_dir_recursive(list, child_disk, child_pak)) {
                closedir(dir);
                return false;
            }
        } else if (S_ISREG(st.st_mode)) {
            if (!pack_list_add(list, child_disk, child_pak, (uint64_t)st.st_size)) {
                closedir(dir);
                return false;
            }
        }
    }

    closedir(dir);
    return true;
#endif
}

bool si_vfs_pack_dir(const char* src_dir, const char* mount_prefix,
                     const char* out_pak_path, uint32_t* out_file_count) {
    if (!src_dir || !src_dir[0] || !out_pak_path || !out_pak_path[0]) return false;

    PackList list = { nullptr, 0, 0 };
    if (!collect_dir_recursive(&list, src_dir, mount_prefix ? mount_prefix : "assets")) {
        free(list.items);
        fprintf(stderr, "[VFS] Error: could not scan directory '%s'.\n", src_dir);
        return false;
    }

    if (list.count == 0) {
        free(list.items);
        fprintf(stderr, "[VFS] Error: directory '%s' contains no files.\n", src_dir);
        return false;
    }

    FILE* out = fopen(out_pak_path, "wb");
    if (!out) {
        free(list.items);
        fprintf(stderr, "[VFS] Error: could not create '%s'.\n", out_pak_path);
        return false;
    }

    SiPakHeader hdr = {
        .magic      = SI_PAK_MAGIC,
        .version    = SI_PAK_VERSION,
        .file_count = list.count,
        .reserved   = 0
    };

    SiPakEntry* toc = (SiPakEntry*)calloc(list.count, sizeof(SiPakEntry));
    if (!toc) {
        fclose(out);
        free(list.items);
        return false;
    }

    uint64_t data_offset = (uint64_t)sizeof(SiPakHeader) +
                           (uint64_t)list.count * (uint64_t)sizeof(SiPakEntry);
    for (uint32_t i = 0; i < list.count; i++) {
        snprintf(toc[i].path, SI_PAK_PATH_MAX, "%.*s", SI_PAK_PATH_MAX - 1, list.items[i].pak_path);
        toc[i].offset = data_offset;
        toc[i].size   = list.items[i].size;
        data_offset  += list.items[i].size;
    }

    bool ok = (fwrite(&hdr, sizeof(SiPakHeader), 1, out) == 1) &&
              (fwrite(toc, sizeof(SiPakEntry), list.count, out) == list.count);

    unsigned char copy_buf[16384];
    for (uint32_t i = 0; ok && i < list.count; i++) {
        FILE* in = fopen(list.items[i].disk_path, "rb");
        if (!in) {
            fprintf(stderr, "[VFS] Error: could not read '%s'.\n", list.items[i].disk_path);
            ok = false;
            break;
        }
        uint64_t remain = list.items[i].size;
        while (remain > 0) {
            size_t chunk = remain < sizeof(copy_buf) ? (size_t)remain : sizeof(copy_buf);
            size_t n = fread(copy_buf, 1, chunk, in);
            if (n != chunk || fwrite(copy_buf, 1, n, out) != n) {
                ok = false;
                break;
            }
            remain -= (uint64_t)n;
        }
        fclose(in);
    }

    fclose(out);
    free(toc);
    if (out_file_count) *out_file_count = list.count;
    free(list.items);
    return ok;
}

/* ============================================================================
 * Runtime Mount & File Read (Disk First -> Mounted .sipak Fallback)
 * ============================================================================ */

bool si_vfs_mount(const char* pak_path) {
    if (!pak_path || !pak_path[0]) return false;
    FILE* f = fopen(pak_path, "rb");
    if (!f) return false;

    SiPakHeader hdr;
    if (fread(&hdr, sizeof(SiPakHeader), 1, f) != 1 ||
        hdr.magic != SI_PAK_MAGIC || hdr.version != SI_PAK_VERSION ||
        hdr.file_count == 0 || hdr.file_count > SI_PAK_MAX_FILES) {
        fclose(f);
        return false;
    }

    if (fread(g_vfs_entries, sizeof(SiPakEntry), hdr.file_count, f) != hdr.file_count) {
        fclose(f);
        return false;
    }
    fclose(f);

    snprintf(g_vfs_pak_path, sizeof(g_vfs_pak_path), "%.*s",
             (int)(sizeof(g_vfs_pak_path) - 1), pak_path);
    g_vfs_count = hdr.file_count;
    g_vfs_mounted = true;
    return true;
}

bool si_vfs_auto_mount(const char* argv0) {
    if (g_vfs_mounted) return true;
    if (si_vfs_mount("assets.sipak")) return true;

    if (argv0 && argv0[0]) {
        char self_path[1024];
        if (si_get_self_exe_path(argv0, self_path, sizeof(self_path))) {
            char* last_sep = nullptr;
            for (char* p = self_path; *p; p++) {
                if (*p == '/' || *p == '\\') last_sep = p;
            }
            if (last_sep) {
                *last_sep = '\0';
                char sibling[1100];
                snprintf(sibling, sizeof(sibling), "%s/assets.sipak", self_path);
                if (si_vfs_mount(sibling)) return true;
            }
        }
    }
    return false;
}

void si_vfs_unmount(void) {
    g_vfs_mounted = false;
    g_vfs_count = 0;
    g_vfs_pak_path[0] = '\0';
}

bool si_vfs_is_mounted(void) {
    return g_vfs_mounted;
}

static const SiPakEntry* vfs_find_entry(const char* raw_path) {
    if (!g_vfs_mounted || !raw_path || !raw_path[0]) return nullptr;
    char norm[256];
    normalize_rel_path(raw_path, norm, sizeof(norm));
    size_t nlen = strlen(norm);

    /* 1. Exact match */
    for (uint32_t i = 0; i < g_vfs_count; i++) {
        if (strcmp(g_vfs_entries[i].path, norm) == 0) {
            return &g_vfs_entries[i];
        }
    }
    /* 2. Suffix match (e.g. "examples/Game/assets/UI/logo.png" matches "assets/UI/logo.png") */
    for (uint32_t i = 0; i < g_vfs_count; i++) {
        size_t elen = strlen(g_vfs_entries[i].path);
        if (nlen > elen && norm[nlen - elen - 1] == '/' &&
            strcmp(norm + (nlen - elen), g_vfs_entries[i].path) == 0) {
            return &g_vfs_entries[i];
        }
    }
    return nullptr;
}

unsigned char* si_vfs_read_file(const char* path, size_t* out_size) {
    if (out_size) *out_size = 0;
    if (!path || !path[0]) return nullptr;

    /* 1. Try loose file on disk first (instant dev iteration) */
    FILE* f = fopen(path, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz < 0) {
            fclose(f);
            return nullptr;
        }
        unsigned char* buf = (unsigned char*)malloc((size_t)sz + 1);
        if (!buf) {
            fclose(f);
            return nullptr;
        }
        size_t n = fread(buf, 1, (size_t)sz, f);
        fclose(f);
        buf[n] = '\0';
        if (out_size) *out_size = n;
        return buf;
    }

    /* 2. Fallback to mounted .sipak archive */
    const SiPakEntry* ent = vfs_find_entry(path);
    if (!ent) return nullptr;

    FILE* pf = fopen(g_vfs_pak_path, "rb");
    if (!pf) return nullptr;

#ifdef _WIN32
    _fseeki64(pf, (__int64)ent->offset, SEEK_SET);
#else
    fseeko(pf, (off_t)ent->offset, SEEK_SET);
#endif

    unsigned char* buf = (unsigned char*)malloc((size_t)ent->size + 1);
    if (!buf) {
        fclose(pf);
        return nullptr;
    }
    size_t n = fread(buf, 1, (size_t)ent->size, pf);
    fclose(pf);
    if (n != (size_t)ent->size) {
        free(buf);
        return nullptr;
    }
    buf[n] = '\0';
    if (out_size) *out_size = n;
    return buf;
}
