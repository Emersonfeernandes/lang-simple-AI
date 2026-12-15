#ifndef SI_EVENTS_H
#define SI_EVENTS_H

#include "si_common.h"
#include "si_vm.h"

/* Forward declaration to avoid circular dependency */
typedef struct SiScheduler SiScheduler;

#define SI_MAX_EVENT_LISTENERS 64
#define SI_MAX_EVENT_QUEUE     64

typedef struct {
    bool active;
    int  slot_idx;       /* Listening VM slot index in SiScheduler */
    char event_name[64];
    int  func_idx;       /* O(1) 'fn' index in the listener's SiChunk */
} SiEventListener;

typedef struct {
    char    event_name[64];
    SiValue payload;
    bool    has_payload;
} SiQueuedEvent;

typedef struct {
    SiEventListener listeners[SI_MAX_EVENT_LISTENERS];
    SiQueuedEvent   queue[SI_MAX_EVENT_QUEUE];
    int             queue_head;
    int             queue_tail;
    int             queue_count;
} SiEventBus;

void si_event_bus_init(SiEventBus* bus);
void si_event_bus_emit(SiEventBus* bus, const char* event_name, SiValue payload, bool has_payload);
void si_event_bus_dispatch(SiEventBus* bus, SiScheduler* sched);
void si_event_bus_remove_slot(SiEventBus* bus, int slot_idx);

/* Registers event_on(), event_off(), and event_emit() on a VM */
void si_event_bus_register_natives(SiEventBus* bus, SiScheduler* sched, SiVM* vm);

#endif /* SI_EVENTS_H */
