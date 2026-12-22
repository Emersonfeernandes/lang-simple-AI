#include "si_scheduler.h"
#include "si_compiler.h"

#include <stdio.h>
#include <string.h>

static SiScheduler* g_active_scheduler = nullptr;

void si_scheduler_init(SiScheduler* sched, SiEngineContext* engine) {
    memset(sched, 0, sizeof(SiScheduler));
    sched->engine = engine;
    g_active_scheduler = sched;
}

void si_scheduler_set_event_bus(SiScheduler* sched, SiEventBus* bus) {
    if (sched) sched->event_bus = bus;
}

void si_scheduler_free(SiScheduler* sched) {
    for (int i = 0; i < SI_MAX_CACHED_CHUNKS; i++) {
        if (sched->cache[i].in_use) {
            si_chunk_free(&sched->cache[i].chunk);
            sched->cache[i].in_use = false;
        }
    }
    sched->active_count = 0;
    if (g_active_scheduler == sched) {
        g_active_scheduler = nullptr;
    }
}

static SiChunk* find_cached_chunk(SiScheduler* sched, const char* name) {
    for (int i = 0; i < SI_MAX_CACHED_CHUNKS; i++) {
        if (sched->cache[i].in_use && strcmp(sched->cache[i].name, name) == 0) {
            return &sched->cache[i].chunk;
        }
    }
    return nullptr;
}

static SiCachedScript* alloc_cache_entry(SiScheduler* sched, const char* name) {
    for (int i = 0; i < SI_MAX_CACHED_CHUNKS; i++) {
        if (!sched->cache[i].in_use) {
            SiCachedScript* entry = &sched->cache[i];
            snprintf(entry->name, sizeof(entry->name), "%s", name);
            si_chunk_init(&entry->chunk);
            return entry;
        }
    }
    fprintf(stderr, "[Scheduler .si] Cache de bytecode cheio (%d max).\n", SI_MAX_CACHED_CHUNKS);
    return nullptr;
}

static int spawn_vm_slot(SiScheduler* sched, const char* tag, const SiChunk* chunk) {
    if (!chunk) return -1;

    for (int i = 0; i < SI_MAX_CONCURRENT_SCRIPTS; i++) {
        if (!sched->slots[i].active) {
            SiScriptSlot* slot = &sched->slots[i];
            slot->active = true;
            snprintf(slot->tag, sizeof(slot->tag), "%s", tag);

            si_vm_init(&slot->vm);
            slot->vm.user_data = sched->engine;
            si_stdlib_register_all(&slot->vm);
            si_scheduler_register_natives(sched, &slot->vm);
            if (sched->event_bus) {
                si_event_bus_register_natives(sched->event_bus, sched, &slot->vm);
            }

            if (!si_vm_load(&slot->vm, chunk)) {
                slot->active = false;
                return -1;
            }

            sched->active_count++;
            return i;
        }
    }

    fprintf(stderr, "[Scheduler .si] Limite de scripts simultaneos atingido (%d).\n",
            SI_MAX_CONCURRENT_SCRIPTS);
    return -1;
}

int si_scheduler_run_source(SiScheduler* sched, const char* name, const char* source) {
    if (!sched || !name) return -1;

    SiChunk* chunk = find_cached_chunk(sched, name);
    if (!chunk) {
        if (!source) return -1;
        SiCachedScript* entry = alloc_cache_entry(sched, name);
        if (!entry) return -1;

        if (!si_compile_source(source, &entry->chunk)) {
            si_chunk_free(&entry->chunk);
            return -1;
        }
        entry->in_use = true;
        chunk = &entry->chunk;
    }

    return spawn_vm_slot(sched, name, chunk);
}

int si_scheduler_run_file(SiScheduler* sched, const char* filepath) {
    if (!sched || !filepath) return -1;

    SiChunk* chunk = find_cached_chunk(sched, filepath);
    if (!chunk) {
        SiCachedScript* entry = alloc_cache_entry(sched, filepath);
        if (!entry) return -1;

        size_t len = strlen(filepath);
        bool ok = false;
        if (len >= 4 && strcmp(filepath + len - 4, ".sic") == 0) {
            ok = si_chunk_load(&entry->chunk, filepath);
        } else {
            ok = si_compile_file(filepath, &entry->chunk);
        }

        if (!ok) {
            si_chunk_free(&entry->chunk);
            return -1;
        }
        entry->in_use = true;
        chunk = &entry->chunk;
    }

    return spawn_vm_slot(sched, filepath, chunk);
}

int si_scheduler_run_chunk(SiScheduler* sched, const char* name, SiChunk chunk) {
    if (!sched || !name) {
        si_chunk_free(&chunk);
        return -1;
    }

    SiCachedScript* entry = alloc_cache_entry(sched, name);
    if (!entry) {
        si_chunk_free(&chunk);
        return -1;
    }
    entry->chunk = chunk;
    entry->in_use = true;
    return spawn_vm_slot(sched, name, &entry->chunk);
}

void si_scheduler_stop_by_tag(SiScheduler* sched, const char* tag) {
    if (!sched || !tag) return;
    for (int i = 0; i < SI_MAX_CONCURRENT_SCRIPTS; i++) {
        if (sched->slots[i].active && strcmp(sched->slots[i].tag, tag) == 0) {
            sched->slots[i].active = false;
            sched->active_count--;
        }
    }
}

void si_scheduler_stop_all(SiScheduler* sched) {
    if (!sched) return;
    for (int i = 0; i < SI_MAX_CONCURRENT_SCRIPTS; i++) {
        sched->slots[i].active = false;
    }
    sched->active_count = 0;
}

void si_scheduler_update(SiScheduler* sched, float delta_time) {
    if (!sched) return;
    for (int i = 0; i < SI_MAX_CONCURRENT_SCRIPTS; i++) {
        SiScriptSlot* slot = &sched->slots[i];
        if (!slot->active) continue;

        SiVMState st = si_vm_step(&slot->vm, delta_time);
        if (st == SI_VM_FINISHED || st == SI_VM_ERROR) {
            slot->active = false;
            sched->active_count--;
        }
    }
}

/* ============================================================================
 * Script Control Native Functions (.si)
 * ============================================================================ */

static SiValue nat_script_run(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    if (!g_active_scheduler || argv[0].type != SI_TYPE_STR || !argv[0].as.s) {
        return si_val_int(-1);
    }
    return si_val_int(si_scheduler_run_file(g_active_scheduler, argv[0].as.s));
}

static SiValue nat_script_stop(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    if (g_active_scheduler && argv[0].type == SI_TYPE_STR && argv[0].as.s) {
        si_scheduler_stop_by_tag(g_active_scheduler, argv[0].as.s);
    }
    return si_val_void();
}

static SiValue nat_script_count(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc; (void)argv;
    return si_val_int(g_active_scheduler ? g_active_scheduler->active_count : 0);
}

void si_scheduler_register_natives(SiScheduler* sched, SiVM* vm) {
    g_active_scheduler = sched;
    (void)si_register_native(vm, "script_run",   nat_script_run);
    (void)si_register_native(vm, "script_stop",  nat_script_stop);
    (void)si_register_native(vm, "script_count", nat_script_count);
}
