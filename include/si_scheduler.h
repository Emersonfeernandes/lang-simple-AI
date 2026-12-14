#ifndef SI_SCHEDULER_H
#define SI_SCHEDULER_H

#include "si_common.h"
#include "si_vm.h"
#include "si_stdlib.h"
#include "si_events.h"

#define SI_MAX_CONCURRENT_SCRIPTS 32
#define SI_MAX_CACHED_CHUNKS      32

typedef struct {
    char    name[128];
    SiChunk chunk;
    bool    in_use;
} SiCachedScript;

typedef struct {
    bool   active;
    char   tag[128];
    SiVM   vm;
} SiScriptSlot;

typedef struct SiScheduler {
    SiEngineContext* engine;
    SiEventBus*      event_bus;
    SiCachedScript   cache[SI_MAX_CACHED_CHUNKS];
    SiScriptSlot     slots[SI_MAX_CONCURRENT_SCRIPTS];
    int              active_count;
} SiScheduler;

/* Inicializa e libera o gerenciador de scripts cooperativos */
void si_scheduler_init(SiScheduler* sched, SiEngineContext* engine);
void si_scheduler_set_event_bus(SiScheduler* sched, SiEventBus* bus);
void si_scheduler_free(SiScheduler* sched);

/* Compila (ou reutiliza do cache) e inicia uma nova instância de script no pool */
int  si_scheduler_run_source(SiScheduler* sched, const char* name, const char* source);
int  si_scheduler_run_file(SiScheduler* sched, const char* filepath);
int  si_scheduler_run_chunk(SiScheduler* sched, const char* name, SiChunk chunk);

/* Encerra scripts por tag/nome ou limpa todos os slots ativos */
void si_scheduler_stop_by_tag(SiScheduler* sched, const char* tag);
void si_scheduler_stop_all(SiScheduler* sched);

/* Avança todas as VMs ativas em paralelo (chamado 1x por frame no game loop) */
void si_scheduler_update(SiScheduler* sched, float delta_time);

/* Registra script_run(), script_stop(), script_count() em uma VM */
void si_scheduler_register_natives(SiScheduler* sched, SiVM* vm);

#endif /* SI_SCHEDULER_H */
