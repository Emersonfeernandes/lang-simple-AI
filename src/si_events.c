#include "si_events.h"
#include "si_scheduler.h"

#include <stdio.h>
#include <string.h>

static SiEventBus*  g_event_bus = nullptr;
static SiScheduler* g_sched_ref = nullptr;

void si_event_bus_init(SiEventBus* bus) {
    memset(bus, 0, sizeof(SiEventBus));
    g_event_bus = bus;
}

void si_event_bus_remove_slot(SiEventBus* bus, int slot_idx) {
    if (!bus) return;
    for (int i = 0; i < SI_MAX_EVENT_LISTENERS; i++) {
        if (bus->listeners[i].active && bus->listeners[i].slot_idx == slot_idx) {
            bus->listeners[i].active = false;
        }
    }
}

void si_event_bus_emit(SiEventBus* bus, const char* event_name, SiValue payload, bool has_payload) {
    if (!bus || !event_name) return;
    if (bus->queue_count >= SI_MAX_EVENT_QUEUE) {
        fprintf(stderr, "[EventBus .si] Fila de eventos cheia! Evento '%s' descartado.\n", event_name);
        return;
    }

    SiQueuedEvent* ev = &bus->queue[bus->queue_tail];
    snprintf(ev->event_name, sizeof(ev->event_name), "%s", event_name);
    ev->payload     = payload;
    ev->has_payload = has_payload;

    bus->queue_tail = (bus->queue_tail + 1) % SI_MAX_EVENT_QUEUE;
    bus->queue_count++;
}

void si_event_bus_dispatch(SiEventBus* bus, SiScheduler* sched) {
    if (!bus || !sched) return;

    /* Remove listeners belonging to scripts that have finished or errored */
    for (int i = 0; i < SI_MAX_EVENT_LISTENERS; i++) {
        if (bus->listeners[i].active) {
            int slot = bus->listeners[i].slot_idx;
            if (slot < 0 || slot >= SI_MAX_CONCURRENT_SCRIPTS || !sched->slots[slot].active) {
                bus->listeners[i].active = false;
            }
        }
    }

    int to_process = bus->queue_count;
    while (to_process-- > 0 && bus->queue_count > 0) {
        SiQueuedEvent ev = bus->queue[bus->queue_head];
        bus->queue_head = (bus->queue_head + 1) % SI_MAX_EVENT_QUEUE;
        bus->queue_count--;

        for (int i = 0; i < SI_MAX_EVENT_LISTENERS; i++) {
            SiEventListener* lst = &bus->listeners[i];
            if (!lst->active) continue;

            if (strcmp(lst->event_name, ev.event_name) == 0) {
                SiScriptSlot* slot = &sched->slots[lst->slot_idx];
                if (slot->active) {
                    (void)si_vm_invoke_callback(&slot->vm, lst->func_idx, ev.payload, ev.has_payload);
                }
            }
        }
    }
}

/* ============================================================================
 * Event Bus Native Functions (.si)
 * ============================================================================ */

static int find_slot_by_vm(SiScheduler* sched, SiVM* vm) {
    if (!sched) return -1;
    for (int i = 0; i < SI_MAX_CONCURRENT_SCRIPTS; i++) {
        if (sched->slots[i].active && &sched->slots[i].vm == vm) {
            return i;
        }
    }
    return -1;
}

static int find_func_in_chunk(const SiChunk* chunk, const char* fn_name) {
    if (!chunk || !fn_name) return -1;
    for (uint32_t i = 0; i < chunk->function_count; i++) {
        if (strcmp(chunk->functions[i].name, fn_name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static SiValue nat_event_on(SiVM* vm, int argc, SiValue* argv) {
    if (!g_event_bus || argc < 2 || argv[0].type != SI_TYPE_STR || argv[1].type != SI_TYPE_STR) {
        return si_val_bool(false);
    }

    const char* event_name = argv[0].as.s;
    const char* fn_name    = argv[1].as.s;
    int slot_idx = find_slot_by_vm(g_sched_ref, vm);
    int func_idx = find_func_in_chunk(vm->chunk, fn_name);

    if (slot_idx < 0 || func_idx < 0) {
        fprintf(stderr, "[EventBus .si] Falha ao inscrever '%s' na funcao '%s'.\n",
                event_name ? event_name : "", fn_name ? fn_name : "");
        return si_val_bool(false);
    }

    for (int i = 0; i < SI_MAX_EVENT_LISTENERS; i++) {
        if (!g_event_bus->listeners[i].active) {
            SiEventListener* lst = &g_event_bus->listeners[i];
            lst->active   = true;
            lst->slot_idx = slot_idx;
            lst->func_idx = func_idx;
            snprintf(lst->event_name, sizeof(lst->event_name), "%s", event_name);
            return si_val_bool(true);
        }
    }

    return si_val_bool(false);
}

static SiValue nat_event_off(SiVM* vm, int argc, SiValue* argv) {
    if (!g_event_bus || argc < 1 || argv[0].type != SI_TYPE_STR || !argv[0].as.s) {
        return si_val_void();
    }
    int slot_idx = find_slot_by_vm(g_sched_ref, vm);

    for (int i = 0; i < SI_MAX_EVENT_LISTENERS; i++) {
        SiEventListener* lst = &g_event_bus->listeners[i];
        if (lst->active && lst->slot_idx == slot_idx &&
            strcmp(lst->event_name, argv[0].as.s) == 0) {
            lst->active = false;
        }
    }
    return si_val_void();
}

static SiValue nat_event_emit(SiVM* vm, int argc, SiValue* argv) {
    (void)vm;
    if (!g_event_bus || argc < 1 || argv[0].type != SI_TYPE_STR || !argv[0].as.s) {
        return si_val_void();
    }
    bool has_payload = (argc >= 2);
    SiValue payload = has_payload ? argv[1] : si_val_void();
    si_event_bus_emit(g_event_bus, argv[0].as.s, payload, has_payload);
    return si_val_void();
}

void si_event_bus_register_natives(SiEventBus* bus, SiScheduler* sched, SiVM* vm) {
    g_event_bus = bus;
    g_sched_ref = sched;
    (void)si_register_native(vm, "event_on",   nat_event_on);
    (void)si_register_native(vm, "event_off",  nat_event_off);
    (void)si_register_native(vm, "event_emit", nat_event_emit);
}
