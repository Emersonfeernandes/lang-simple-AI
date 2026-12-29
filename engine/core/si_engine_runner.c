#include "si_engine_runner.h"
#include "si_stdlib.h"
#include "si_scheduler.h"
#include "si_package.h"

#include "si_window.h"
#include "si_timer.h"
#include "si_backend_bind.h"
#include "../input/si_input.h"
#include "../graphics/si_renderer.h"
#include "../graphics/si_shader.h"
#include "../2d/si_renderer2d.h"
#include "../3d/si_renderer3d.h"
#include "../resources/si_resources.h"
#include "../audio/si_audio.h"

#include <stdio.h>
#include <string.h>

#define SI_KEY_SPACE 32
#define SI_KEY_A     65
#define SI_KEY_D     68
#define SI_KEY_S     83
#define SI_KEY_W     87

static const char* SCRIPT_DEMO_MISSAO =
    "debug_log(\"[Missao] Guarda inicial posicionado.\")\n"
    "entity jogador = entity_find(\"Player\")\n"
    "entity guarda = entity_spawn(\"Guarda\", vec3(4.0, 0.5, -4.0), quat_euler(0.0, 0.0, 0.0))\n"
    "\n"
    "while entity_is_valid(guarda) {\n"
    "    vec3 pos_jog = transform_get_pos(jogador)\n"
    "    vec3 pos_grd = transform_get_pos(guarda)\n"
    "    float dist = vec3_distance(pos_jog, pos_grd)\n"
    "\n"
    "    transform_look_at(guarda, pos_jog)\n"
    "\n"
    "    if dist < 5.0 {\n"
    "        entity_set_color(guarda, color(1.0, 0.45, 0.0, 1.0))\n"
    "        debug_draw_line(pos_grd, pos_jog, color(1.0, 0.0, 0.0, 1.0), 0.03)\n"
    "    } else {\n"
    "        entity_set_color(guarda, color(0.85, 0.15, 0.15, 1.0))\n"
    "        debug_draw_line(pos_grd, pos_jog, color(0.15, 0.8, 0.2, 1.0), 0.03)\n"
    "    }\n"
    "\n"
    "    wait(0.0)\n"
    "}\n";

static const char* SCRIPT_DEMO_REFORCO =
    "debug_log(\"[Evento] Reforco acionado! Dura 4 segundos.\")\n"
    "entity jogador = entity_find(\"Player\")\n"
    "float rx = math_random_range(-6.0, 6.0)\n"
    "float rz = math_random_range(-6.0, 6.0)\n"
    "entity drone = entity_spawn(\"Drone\", vec3(rx, 1.5, rz), quat_euler(0.0, 0.0, 0.0))\n"
    "entity_set_color(drone, color(1.0, 0.6, 0.0, 1.0))\n"
    "\n"
    "float tempo = 0.0\n"
    "while tempo < 4.0 {\n"
    "    vec3 pos_jog = transform_get_pos(jogador)\n"
    "    vec3 pos_drn = transform_get_pos(drone)\n"
    "    transform_look_at(drone, pos_jog)\n"
    "    debug_draw_line(pos_drn, pos_jog, color(1.0, 0.5, 0.0, 1.0), 0.03)\n"
    "    tempo = tempo + time_delta()\n"
    "    wait(0.0)\n"
    "}\n"
    "\n"
    "entity_destroy(drone, 0.0)\n"
    "debug_log(\"[Evento] Drone de reforco encerrado.\")\n";

int si_engine_run_window(const char* argv0, const char* script_path,
                         const SiChunk* embedded_chunk) {
    char window_title[128] = "Simple Engine (.si)";
    if (embedded_chunk) {
        char self_path[1024];
        if (si_get_self_exe_path(argv0, self_path, sizeof(self_path))) {
            const char* base = self_path;
            for (const char* p = self_path; *p; p++) {
                if (*p == '/' || *p == '\\') base = p + 1;
            }
            snprintf(window_title, sizeof(window_title), "%.96s (Simple Engine)", base);
        }
    } else if (script_path && script_path[0]) {
        snprintf(window_title, sizeof(window_title), "%.96s - Simple Engine", script_path);
    }

    si_window_init(1280, 720, window_title);
    si_window_set_target_fps(60);
    si_resources_init();
    si_shader_init();
    si_audio_init();

    static SiEngineContext engine;
    si_engine_init(&engine);
    engine.headless_log = false;
    si_engine_attach_gfx_backend(&engine);

    SiHandle player = si_engine_create_entity(&engine, "Player", "jogador",
                                              (SiVec3){ 0.0f, 0.5f, 0.0f },
                                              (SiQuat){ 0.0f, 0.0f, 0.0f, 1.0f });
    SiEntitySlot* player_ptr = si_engine_get_entity(&engine, player);
    if (player_ptr) {
        player_ptr->tint = (SiColor){ 0.0f, 0.47f, 0.95f, 1.0f };
    }

    static SiEventBus event_bus;
    si_event_bus_init(&event_bus);

    static SiScheduler scheduler;
    si_scheduler_init(&scheduler, &engine);
    si_scheduler_set_event_bus(&scheduler, &event_bus);

    bool is_default_demo = (!embedded_chunk && (!script_path || !script_path[0]));
    if (embedded_chunk) {
        si_scheduler_run_chunk(&scheduler, "embedded", *embedded_chunk);
    } else if (script_path && script_path[0]) {
        si_scheduler_run_file(&scheduler, script_path);
    } else {
        si_scheduler_run_source(&scheduler, "missao_principal", SCRIPT_DEMO_MISSAO);
    }

    si_renderer_set_clear_color((SiColor){ 0.96f, 0.96f, 0.96f, 1.0f });
    si_renderer_set_mode_2d(false);
    si_camera2d_set((SiVec2){ 0.0f, 0.0f }, 1.0f);

    /* Automatically load sibling .siscene layout (if created by 'simple edit3d') */
    si_scene_layout_clear();
    if (script_path && script_path[0]) {
        si_scene_layout_load(script_path);
    } else if (embedded_chunk) {
        char self_path[1024];
        if (si_get_self_exe_path(argv0, self_path, sizeof(self_path))) {
            si_scene_layout_load(self_path);
        }
    }

    const SiColor text_dark = { 0.31f, 0.31f, 0.31f, 1.0f };
    const SiColor text_red  = { 0.75f, 0.13f, 0.22f, 1.0f };

    while (!si_window_should_close()) {
        float dt = si_timer_get_delta();
        si_input_sync_to_engine(&engine);

        if (is_default_demo && !si_renderer_is_mode_2d()) {
            SiEntitySlot* p = si_engine_get_entity(&engine, player);
            if (p) {
                if (si_input_key_down(SI_KEY_W)) p->pos.z -= 5.0f * dt;
                if (si_input_key_down(SI_KEY_S)) p->pos.z += 5.0f * dt;
                if (si_input_key_down(SI_KEY_A)) p->pos.x -= 5.0f * dt;
                if (si_input_key_down(SI_KEY_D)) p->pos.x += 5.0f * dt;
            }

            if (si_input_key_pressed(SI_KEY_SPACE)) {
                si_scheduler_run_source(&scheduler, "evento_reforco", SCRIPT_DEMO_REFORCO);
            }
        }

        /* Reset static 2D & 3D queues so scripts enqueue this frame's draw calls */
        si_renderer2d_begin_queue();
        si_renderer3d_begin_queue();

        si_audio_update();
        si_engine_update(&engine, dt);
        si_event_bus_dispatch(&event_bus, &scheduler);
        si_scheduler_update(&scheduler, engine.delta_time);

        /* Apply saved directional light override from .siscene if present */
        SiVec3 ov_light_dir;
        if (si_scene_layout_get_light(&ov_light_dir)) {
            si_light_set_dir(ov_light_dir, si_light_get_diffuse(), 1.0f);
        }

        si_renderer_begin_frame(si_renderer_get_clear_color());
            if (!si_renderer_is_mode_2d()) {
                si_renderer_render_engine_3d(&engine);
                if (is_default_demo) {
                    si_renderer_draw_text("WASD: Move Player | SPACE: Spawn parallel .si Drone", 20, 20, 20, text_dark);
                    char hud_buf[96];
                    snprintf(hud_buf, sizeof(hud_buf), "Active .si scripts: %d / %d",
                             scheduler.active_count, SI_MAX_CONCURRENT_SCRIPTS);
                    si_renderer_draw_text(hud_buf, 20, 50, 20, text_red);
                }
                si_renderer_draw_fps(si_window_get_width() - 95, 16);
            }
            /* Flush all script-enqueued 2D draw calls AFTER glClear and BEFORE SwapBuffers */
            si_renderer2d_flush();
        si_renderer_end_frame();
    }

    si_scheduler_free(&scheduler);
    si_audio_shutdown();
    si_shader_shutdown();
    si_resources_shutdown();
    si_window_close();
    return 0;
}
