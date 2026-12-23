#include "si_input.h"
#include "../core/si_platform_internal.h"
#include <string.h>

/* ============================================================================
 * Dynamic XInput loader (works on all Windows versions without -lxinput)
 * ============================================================================ */

typedef struct {
    WORD  wButtons;
    BYTE  bLeftTrigger;
    BYTE  bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
} SiXInputGamepad;

typedef struct {
    DWORD           dwPacketNumber;
    SiXInputGamepad Gamepad;
} SiXInputState;

typedef DWORD (WINAPI *SiXInputGetStateFn)(DWORD dwUserIndex, SiXInputState* pState);

static SiXInputGetStateFn g_xinput_get_state = NULL;
static bool               g_xinput_tried     = false;
static SiXInputState      g_pad_curr[4];
static SiXInputState      g_pad_prev[4];
static bool               g_pad_avail[4];

static void ensure_xinput(void) {
    if (g_xinput_tried) return;
    g_xinput_tried = true;
    HMODULE dll = LoadLibraryA("xinput1_4.dll");
    if (!dll) dll = LoadLibraryA("xinput9_1_0.dll");
    if (!dll) dll = LoadLibraryA("xinput1_3.dll");
    if (dll) {
        FARPROC p = GetProcAddress(dll, "XInputGetState");
        memcpy(&g_xinput_get_state, &p, sizeof(g_xinput_get_state));
    }
}

static void poll_gamepads(void) {
    ensure_xinput();
    if (!g_xinput_get_state) return;
    for (int i = 0; i < 4; i++) {
        g_pad_prev[i] = g_pad_curr[i];
        DWORD res = g_xinput_get_state((DWORD)i, &g_pad_curr[i]);
        g_pad_avail[i] = (res == ERROR_SUCCESS);
        if (!g_pad_avail[i]) {
            memset(&g_pad_curr[i], 0, sizeof(g_pad_curr[i]));
        }
    }
}

/* ============================================================================
 * Keyboard (ASCII uppercase / Win32 VK codes match 1:1 for A-Z, 0-9, SPACE)
 * ============================================================================ */

bool si_input_key_pressed(int key_code) {
    if (key_code < 0 || key_code >= SI_PLAT_MAX_KEYS) return false;
    return g_si_plat.keys_curr[key_code] && !g_si_plat.keys_prev[key_code];
}

bool si_input_key_down(int key_code) {
    if (key_code < 0 || key_code >= SI_PLAT_MAX_KEYS) return false;
    return g_si_plat.keys_curr[key_code] != 0;
}

bool si_input_key_released(int key_code) {
    if (key_code < 0 || key_code >= SI_PLAT_MAX_KEYS) return false;
    return !g_si_plat.keys_curr[key_code] && g_si_plat.keys_prev[key_code];
}

/* ============================================================================
 * Mouse
 * ============================================================================ */

bool si_input_mouse_pressed(int button) {
    if (button < 0 || button >= SI_PLAT_MAX_MOUSE) return false;
    return g_si_plat.mouse_curr[button] && !g_si_plat.mouse_prev[button];
}

bool si_input_mouse_down(int button) {
    if (button < 0 || button >= SI_PLAT_MAX_MOUSE) return false;
    return g_si_plat.mouse_curr[button] != 0;
}

SiVec2 si_input_mouse_pos(void) {
    return (SiVec2){ g_si_plat.mouse_x, g_si_plat.mouse_y };
}

SiVec2 si_input_mouse_delta(void) {
    return (SiVec2){ g_si_plat.mouse_dx, g_si_plat.mouse_dy };
}

float si_input_mouse_wheel(void) {
    return g_si_plat.mouse_wheel;
}

/* ============================================================================
 * Gamepad (XInput)
 * ============================================================================ */

bool si_input_gamepad_available(int gamepad) {
    if (gamepad < 0 || gamepad >= 4) return false;
    return g_pad_avail[gamepad];
}

bool si_input_gamepad_button_pressed(int gamepad, int button) {
    if (gamepad < 0 || gamepad >= 4 || !g_pad_avail[gamepad]) return false;
    if (button < 0 || button >= 16) return false;
    WORD mask = (WORD)(1U << (unsigned int)button);
    return ((g_pad_curr[gamepad].Gamepad.wButtons & mask) != 0) &&
           ((g_pad_prev[gamepad].Gamepad.wButtons & mask) == 0);
}

static float norm_stick(SHORT v) {
    float f = (float)v / 32767.0f;
    if (f > -0.12f && f < 0.12f) return 0.0f;
    return f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f);
}

float si_input_gamepad_axis(int gamepad, int axis) {
    if (gamepad < 0 || gamepad >= 4 || !g_pad_avail[gamepad]) return 0.0f;
    const SiXInputGamepad* g = &g_pad_curr[gamepad].Gamepad;
    switch (axis) {
        case 0: return norm_stick(g->sThumbLX);
        case 1: return norm_stick(g->sThumbLY);
        case 2: return norm_stick(g->sThumbRX);
        case 3: return norm_stick(g->sThumbRY);
        case 4: return (float)g->bLeftTrigger / 255.0f;
        case 5: return (float)g->bRightTrigger / 255.0f;
        default: return 0.0f;
    }
}

/* ============================================================================
 * Sync into SiEngineContext (zero malloc)
 * ============================================================================ */

void si_input_sync_to_engine(SiEngineContext* engine) {
    if (!engine) return;
    poll_gamepads();

    int n = SI_ENGINE_MAX_KEYS < SI_PLAT_MAX_KEYS ? SI_ENGINE_MAX_KEYS : SI_PLAT_MAX_KEYS;
    for (int k = 0; k < n; k++) {
        bool curr = g_si_plat.keys_curr[k] != 0;
        bool prev = g_si_plat.keys_prev[k] != 0;
        engine->keys_down[k]     = curr;
        engine->keys_pressed[k]  = curr && !prev;
        engine->keys_released[k] = !curr && prev;
    }

    for (int b = 0; b < 3; b++) {
        engine->mouse_buttons[b] = g_si_plat.mouse_curr[b] != 0;
    }
    engine->mouse_pos.x = g_si_plat.mouse_x;
    engine->mouse_pos.y = g_si_plat.mouse_y;
    engine->screen_width  = (float)g_si_plat.width;
    engine->screen_height = (float)g_si_plat.height;

    float h = 0.0f, v = 0.0f;
    if (si_input_key_down('D') || si_input_key_down(VK_RIGHT)) h += 1.0f;
    if (si_input_key_down('A') || si_input_key_down(VK_LEFT))  h -= 1.0f;
    if (si_input_key_down('W') || si_input_key_down(VK_UP))    v += 1.0f;
    if (si_input_key_down('S') || si_input_key_down(VK_DOWN))  v -= 1.0f;
    engine->axis_horizontal = h;
    engine->axis_vertical   = v;
}
