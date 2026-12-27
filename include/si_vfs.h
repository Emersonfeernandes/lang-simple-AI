#ifndef SI_VFS_H
#define SI_VFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ============================================================================
 * Simple Virtual File System (assets.sipak — Pure C23, Zero External Deps)
 *
 * Binary format ("SIPK" v1):
 *   [SiPakHeader]  magic='SIPK' (4B) | version=1 (4B) | file_count (4B) | reserved (4B)
 *   [SiPakEntry]   * file_count : path[128] | offset (uint64) | size (uint64)
 *   [Raw Payloads] concatenated file bytes
 *
 * Lookup priority:
 *   1. Loose file on disk (instant edit workflow during development)
 *   2. Mounted .sipak archive (clean single-archive distribution)
 * ============================================================================ */

#define SI_PAK_MAGIC     0x4B504953U /* "SIPK" in little-endian */
#define SI_PAK_VERSION   1U
#define SI_PAK_PATH_MAX  128
#define SI_PAK_MAX_FILES 512

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t file_count;
    uint32_t reserved;
} SiPakHeader;

typedef struct {
    char     path[SI_PAK_PATH_MAX];
    uint64_t offset;
    uint64_t size;
} SiPakEntry;

/* Packs all files recursively from src_dir into out_pak_path under mount_prefix (e.g. "assets"). */
[[nodiscard]] bool si_vfs_pack_dir(const char* src_dir, const char* mount_prefix,
                                   const char* out_pak_path, uint32_t* out_file_count);

/* Mounts an existing .sipak archive into the static in-memory TOC (zero malloc). */
bool si_vfs_mount(const char* pak_path);

/* Auto-mounts "assets.sipak" from current working directory or alongside argv0 executable. */
bool si_vfs_auto_mount(const char* argv0);

/* Unmounts the active .sipak archive. */
void si_vfs_unmount(void);

/* Returns true if a .sipak archive is currently mounted. */
bool si_vfs_is_mounted(void);

/*
 * Reads a file from disk (first) or from the mounted .sipak archive (fallback).
 * Returns a heap-allocated NUL-terminated buffer (caller must free()) and sets *out_size.
 * Returns nullptr if not found.
 */
unsigned char* si_vfs_read_file(const char* path, size_t* out_size);

#endif /* SI_VFS_H */
