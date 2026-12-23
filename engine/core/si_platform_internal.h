#ifndef SI_ENGINE_PLATFORM_INTERNAL_H
#define SI_ENGINE_PLATFORM_INTERNAL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#include <stdbool.h>
#include <stdint.h>

#define SI_PLAT_MAX_KEYS  512
#define SI_PLAT_MAX_MOUSE 5

typedef struct {
    HWND     hwnd;
    HDC      hdc;
    HGLRC    hglrc;
    int      width;
    int      height;
    int      target_fps;
    bool     should_close;
    bool     initialized;
    bool     is_fullscreen;

    /* High-resolution timer */
    int64_t  qpc_freq;
    int64_t  start_tick;
    int64_t  last_frame_tick;
    float    delta_time;
    double   elapsed_time;
    int      fps;
    double   fps_accum;
    int      fps_frames;

    /* Raw input state (double-buffered for pressed/released edges) */
    uint8_t  keys_curr[SI_PLAT_MAX_KEYS];
    uint8_t  keys_prev[SI_PLAT_MAX_KEYS];
    uint8_t  mouse_curr[SI_PLAT_MAX_MOUSE];
    uint8_t  mouse_prev[SI_PLAT_MAX_MOUSE];
    float    mouse_x;
    float    mouse_y;
    float    mouse_prev_x;
    float    mouse_prev_y;
    float    mouse_dx;
    float    mouse_dy;
    float    mouse_wheel;
    bool     mouse_has_pos;
    bool     cursor_visible;
    bool     cursor_locked;
} SiPlatformState;

extern SiPlatformState g_si_plat;

void si_platform_swap_and_pace(void);

#endif /* SI_ENGINE_PLATFORM_INTERNAL_H */
