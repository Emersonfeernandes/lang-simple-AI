#include "si_common.h"
#include "si_stdlib.h"
#include "si_scheduler.h"
#include "si_package.h"

#include "raylib.h"
#include <stdio.h>
#include <string.h>

/* Script 1: Missao principal — guarda observa o jogador e muda cor/linha por distancia */
static const char* SCRIPT_MISSAO =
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

/* Script 2: Evento paralelo — spawna drone temporario por 4 segundos e se autodestroi */
static const char* SCRIPT_EVENTO_REFORCO =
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

static inline Vector3 to_rl_vec3(SiVec3 v) {
    return (Vector3){ v.x, v.y, v.z };
}

static inline Color to_rl_color(SiColor c) {
    float r = c.r < 0.0f ? 0.0f : (c.r > 1.0f ? 1.0f : c.r);
    float g = c.g < 0.0f ? 0.0f : (c.g > 1.0f ? 1.0f : c.g);
    float b = c.b < 0.0f ? 0.0f : (c.b > 1.0f ? 1.0f : c.b);
    float a = c.a < 0.0f ? 0.0f : (c.a > 1.0f ? 1.0f : c.a);
    return (Color){
        (unsigned char)(r * 255.0f),
        (unsigned char)(g * 255.0f),
        (unsigned char)(b * 255.0f),
        (unsigned char)(a * 255.0f)
    };
}

static void sync_raylib_input(SiEngineContext* engine) {
    Vector2 mp = GetMousePosition();
    engine->mouse_pos.x = mp.x;
    engine->mouse_pos.y = mp.y;

    engine->mouse_buttons[0] = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    engine->mouse_buttons[1] = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    engine->mouse_buttons[2] = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);

    float h = 0.0f, v = 0.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) h += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  h -= 1.0f;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    v += 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  v -= 1.0f;
    engine->axis_horizontal = h;
    engine->axis_vertical = v;

    /* Sincroniza teclas comuns */
    for (int k = 32; k < 350 && k < SI_ENGINE_MAX_KEYS; k++) {
        engine->keys_down[k]     = IsKeyDown(k);
        engine->keys_pressed[k]  = IsKeyPressed(k);
        engine->keys_released[k] = IsKeyReleased(k);
    }
}

static void render_engine_3d(SiEngineContext* engine) {
    Camera3D cam;
    cam.position   = to_rl_vec3(engine->cam_pos);
    cam.target     = to_rl_vec3(engine->cam_target);
    cam.up         = (Vector3){ 0.0f, 1.0f, 0.0f };
    cam.fovy       = engine->cam_fov;
    cam.projection = CAMERA_PERSPECTIVE;

    BeginMode3D(cam);
        DrawGrid(20, 1.0f);

        for (uint16_t i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
            SiEntitySlot* e = &engine->entities[i];
            if (!e->occupied || !e->active) continue;

            SiHandle handle = ((uint32_t)e->generation << 16) | (uint32_t)(i + 1U);
            SiVec3 wpos = si_engine_get_world_pos(engine, handle);
            Vector3 rl_pos = to_rl_vec3(wpos);
            Vector3 rl_scale = to_rl_vec3(e->scale);

            DrawCubeV(rl_pos, rl_scale, to_rl_color(e->tint));
            DrawCubeWiresV(rl_pos, rl_scale, BLACK);

            /* Vetor frontal local em amarelo para visualizar rotacao/look_at */
            SiVec3 fwd = si_quat_rotate_vec3(e->rot, (SiVec3){ 0.0f, 0.0f, 1.0f });
            Vector3 tip = {
                rl_pos.x + fwd.x * 1.2f,
                rl_pos.y + fwd.y * 1.2f,
                rl_pos.z + fwd.z * 1.2f
            };
            DrawLine3D(rl_pos, tip, YELLOW);
        }

        for (int i = 0; i < engine->debug_line_count; i++) {
            SiDebugLine* dl = &engine->debug_lines[i];
            DrawLine3D(to_rl_vec3(dl->start), to_rl_vec3(dl->end), to_rl_color(dl->color));
        }
    EndMode3D();
}

int main(int argc, char** argv) {
    /* Detecta se este executável foi empacotado com 'simple build <script.si>' */
    SiChunk embedded_chunk;
    bool is_packaged = si_package_load_self(argv[0], &embedded_chunk);

    char window_title[128] = "Motor C + Raylib + Scheduler Multi-Script (.si)";
    if (is_packaged) {
        char self_path[1024];
        if (si_get_self_exe_path(argv[0], self_path, sizeof(self_path))) {
            const char* base = self_path;
            for (const char* p = self_path; *p; p++) {
                if (*p == '/' || *p == '\\') base = p + 1;
            }
            snprintf(window_title, sizeof(window_title), "%.96s (Simple Engine)", base);
        }
    }

    InitWindow(1280, 720, window_title);
    SetTargetFPS(60);

    /* 1. Inicializa o contexto da engine em memoria estatica (.bss — zero malloc) */
    static SiEngineContext engine;
    si_engine_init(&engine);
    engine.headless_log = false; /* Desenha linhas em 3D sem poluir o terminal */

    /* Cria o Player azul controlavel com WASD */
    SiHandle player = si_engine_create_entity(&engine, "Player", "jogador",
                                              (SiVec3){ 0.0f, 0.5f, 0.0f },
                                              (SiQuat){ 0.0f, 0.0f, 0.0f, 1.0f });
    SiEntitySlot* player_ptr = si_engine_get_entity(&engine, player);
    if (player_ptr) {
        player_ptr->tint = (SiColor){ 0.0f, 0.47f, 0.95f, 1.0f };
    }

    /* 2. Inicializa o Event Bus e o Scheduler multi-script com cache de bytecode */
    static SiEventBus event_bus;
    si_event_bus_init(&event_bus);

    static SiScheduler scheduler;
    si_scheduler_init(&scheduler, &engine);
    si_scheduler_set_event_bus(&scheduler, &event_bus);

    if (is_packaged) {
        si_scheduler_run_chunk(&scheduler, "embedded", embedded_chunk);
    } else if (argc > 1) {
        si_scheduler_run_file(&scheduler, argv[1]);
    } else {
        si_scheduler_run_source(&scheduler, "missao_principal", SCRIPT_MISSAO);
    }

    /* 3. Game Loop 60 FPS */
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        sync_raylib_input(&engine);

        /* Movimento do Player via WASD */
        SiEntitySlot* p = si_engine_get_entity(&engine, player);
        if (p) {
            if (IsKeyDown(KEY_W)) p->pos.z -= 5.0f * dt;
            if (IsKeyDown(KEY_S)) p->pos.z += 5.0f * dt;
            if (IsKeyDown(KEY_A)) p->pos.x -= 5.0f * dt;
            if (IsKeyDown(KEY_D)) p->pos.x += 5.0f * dt;
        }

        /* Disparo de evento paralelo em C: cada ESPACO inicia outro drone .si usando o cache! */
        if (IsKeyPressed(KEY_SPACE)) {
            si_scheduler_run_source(&scheduler, "evento_reforco", SCRIPT_EVENTO_REFORCO);
        }

        /* Avanca timers/entidades, despacha Event Bus e executa todas as VMs em paralelo */
        si_engine_update(&engine, dt);
        si_event_bus_dispatch(&event_bus, &scheduler);
        si_scheduler_update(&scheduler, engine.delta_time);

        BeginDrawing();
            ClearBackground(RAYWHITE);
            render_engine_3d(&engine);

            DrawText("WASD: Mover Jogador | ESPACO: Disparar Evento .si (Drone paralelo)", 20, 20, 20, DARKGRAY);
            DrawText(TextFormat("Scripts .si ativos simultaneamente: %d / %d",
                                scheduler.active_count, SI_MAX_CONCURRENT_SCRIPTS),
                     20, 50, 20, MAROON);
            DrawFPS(20, 80);
        EndDrawing();
    }

    si_scheduler_free(&scheduler);
    CloseWindow();
    return 0;
}
