#include "si_window.h"
#include "si_platform_internal.h"
#include "../graphics/si_gl_loader.h"
#include <string.h>

SiPlatformState g_si_plat;

static const char* k_wnd_class = "SimpleEngineWin32GL";

static LRESULT CALLBACK si_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            g_si_plat.should_close = true;
            return 0;
        case WM_DESTROY:
            g_si_plat.should_close = true;
            PostQuitMessage(0);
            return 0;
        case WM_SIZE: {
            int w = (int)LOWORD(lp);
            int h = (int)HIWORD(lp);
            if (w > 0 && h > 0) {
                g_si_plat.width = w;
                g_si_plat.height = h;
                if (g_si_plat.hglrc) {
                    glViewport(0, 0, w, h);
                }
            }
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            unsigned int vk = (unsigned int)wp;
            /* ESC only acts when window_get_full() is active: minimizes the game window */
            if (vk == VK_ESCAPE && g_si_plat.is_fullscreen) {
                ShowWindow(hwnd, SW_MINIMIZE);
            }
            /* Shift + F4 closes the game window cleanly */
            if (vk == VK_F4 && ((GetKeyState(VK_SHIFT) & 0x8000) != 0)) {
                g_si_plat.should_close = true;
            }
            if (vk < SI_PLAT_MAX_KEYS) g_si_plat.keys_curr[vk] = 1;
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            unsigned int vk = (unsigned int)wp;
            if (vk < SI_PLAT_MAX_KEYS) g_si_plat.keys_curr[vk] = 0;
            return 0;
        }
        case WM_LBUTTONDOWN: g_si_plat.mouse_curr[0] = 1; return 0;
        case WM_LBUTTONUP:   g_si_plat.mouse_curr[0] = 0; return 0;
        case WM_RBUTTONDOWN: g_si_plat.mouse_curr[1] = 1; return 0;
        case WM_RBUTTONUP:   g_si_plat.mouse_curr[1] = 0; return 0;
        case WM_MBUTTONDOWN: g_si_plat.mouse_curr[2] = 1; return 0;
        case WM_MBUTTONUP:   g_si_plat.mouse_curr[2] = 0; return 0;
        case WM_MOUSEMOVE: {
            short mx = (short)LOWORD(lp);
            short my = (short)HIWORD(lp);
            g_si_plat.mouse_x = (float)mx;
            g_si_plat.mouse_y = (float)my;
            if (!g_si_plat.mouse_has_pos) {
                g_si_plat.mouse_prev_x = g_si_plat.mouse_x;
                g_si_plat.mouse_prev_y = g_si_plat.mouse_y;
                g_si_plat.mouse_has_pos = true;
            }
            return 0;
        }
        case WM_SETCURSOR: {
            if (!g_si_plat.cursor_visible && LOWORD(lp) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            return DefWindowProcA(hwnd, msg, wp, lp);
        }
        case WM_MOUSEWHEEL: {
            short delta = (short)HIWORD(wp);
            g_si_plat.mouse_wheel += (float)delta / 120.0f;
            return 0;
        }
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

void si_window_init(int width, int height, const char* title) {
    memset(&g_si_plat, 0, sizeof(g_si_plat));
    g_si_plat.width = width > 0 ? width : 1280;
    g_si_plat.height = height > 0 ? height : 720;
    g_si_plat.target_fps = 60;
    g_si_plat.fps = 60;
    g_si_plat.delta_time = 1.0f / 60.0f;
    g_si_plat.cursor_visible = true;
    g_si_plat.cursor_locked = false;

    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    g_si_plat.qpc_freq = freq.QuadPart > 0 ? freq.QuadPart : 1;
    g_si_plat.start_tick = now.QuadPart;
    g_si_plat.last_frame_tick = now.QuadPart;

    HINSTANCE hinst = GetModuleHandleA(NULL);
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = si_wnd_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = k_wnd_class;
    RegisterClassA(&wc);

    RECT rc = { 0, 0, g_si_plat.width, g_si_plat.height };
    DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    AdjustWindowRect(&rc, style, FALSE);

    g_si_plat.hwnd = CreateWindowExA(
        0, k_wnd_class, title ? title : "Simple Engine", style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hinst, NULL
    );
    if (!g_si_plat.hwnd) {
        g_si_plat.should_close = true;
        return;
    }

    g_si_plat.hdc = GetDC(g_si_plat.hwnd);

    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(g_si_plat.hdc, &pfd);
    SetPixelFormat(g_si_plat.hdc, pf, &pfd);

    g_si_plat.hglrc = wglCreateContext(g_si_plat.hdc);
    wglMakeCurrent(g_si_plat.hdc, g_si_plat.hglrc);
    si_gl_load_extensions();

    glViewport(0, 0, g_si_plat.width, g_si_plat.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    ShowWindow(g_si_plat.hwnd, SW_SHOW);
    UpdateWindow(g_si_plat.hwnd);
    g_si_plat.initialized = true;
}

void si_window_close(void) {
    if (!g_si_plat.initialized) return;
    if (g_si_plat.cursor_locked) {
        ClipCursor(nullptr);
        g_si_plat.cursor_locked = false;
    }
    if (!g_si_plat.cursor_visible) {
        while (ShowCursor(TRUE) < 0) {}
        g_si_plat.cursor_visible = true;
    }
    if (g_si_plat.hglrc) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_si_plat.hglrc);
        g_si_plat.hglrc = NULL;
    }
    if (g_si_plat.hdc && g_si_plat.hwnd) {
        ReleaseDC(g_si_plat.hwnd, g_si_plat.hdc);
        g_si_plat.hdc = NULL;
    }
    if (g_si_plat.hwnd) {
        DestroyWindow(g_si_plat.hwnd);
        g_si_plat.hwnd = NULL;
    }
    g_si_plat.initialized = false;
}

bool si_window_should_close(void) {
    if (!g_si_plat.initialized) return true;

    /* Snapshot previous frame's input state for edge detection */
    memcpy(g_si_plat.keys_prev, g_si_plat.keys_curr, sizeof(g_si_plat.keys_curr));
    memcpy(g_si_plat.mouse_prev, g_si_plat.mouse_curr, sizeof(g_si_plat.mouse_curr));
    g_si_plat.mouse_wheel = 0.0f;
    g_si_plat.mouse_prev_x = g_si_plat.mouse_x;
    g_si_plat.mouse_prev_y = g_si_plat.mouse_y;

    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_si_plat.should_close = true;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    /* Compute per-frame mouse delta (supports both free cursor and locked FPS mode) */
    if (g_si_plat.cursor_locked && g_si_plat.hwnd && GetForegroundWindow() == g_si_plat.hwnd) {
        int cx = g_si_plat.width / 2;
        int cy = g_si_plat.height / 2;
        POINT center = { cx, cy };
        ClientToScreen(g_si_plat.hwnd, &center);
        POINT cur = { center.x, center.y };
        if (GetCursorPos(&cur)) {
            g_si_plat.mouse_dx = (float)(cur.x - center.x);
            g_si_plat.mouse_dy = (float)(cur.y - center.y);
        } else {
            g_si_plat.mouse_dx = 0.0f;
            g_si_plat.mouse_dy = 0.0f;
        }
        SetCursorPos(center.x, center.y);
        g_si_plat.mouse_x = (float)cx;
        g_si_plat.mouse_y = (float)cy;
        g_si_plat.mouse_prev_x = (float)cx;
        g_si_plat.mouse_prev_y = (float)cy;
    } else if (g_si_plat.mouse_has_pos) {
        g_si_plat.mouse_dx = g_si_plat.mouse_x - g_si_plat.mouse_prev_x;
        g_si_plat.mouse_dy = g_si_plat.mouse_y - g_si_plat.mouse_prev_y;
    } else {
        g_si_plat.mouse_dx = 0.0f;
        g_si_plat.mouse_dy = 0.0f;
    }

    /* Update high-resolution frame delta & FPS */
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double dt = (double)(now.QuadPart - g_si_plat.last_frame_tick) / (double)g_si_plat.qpc_freq;
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.1) dt = 0.1; /* Clamp huge stalls */
    g_si_plat.last_frame_tick = now.QuadPart;
    g_si_plat.delta_time = (float)dt;
    g_si_plat.elapsed_time = (double)(now.QuadPart - g_si_plat.start_tick) / (double)g_si_plat.qpc_freq;

    g_si_plat.fps_accum += dt;
    g_si_plat.fps_frames++;
    if (g_si_plat.fps_accum >= 0.5) {
        g_si_plat.fps = (int)((double)g_si_plat.fps_frames / g_si_plat.fps_accum + 0.5);
        g_si_plat.fps_accum = 0.0;
        g_si_plat.fps_frames = 0;
    }

    return g_si_plat.should_close;
}

void si_platform_swap_and_pace(void) {
    if (!g_si_plat.initialized || !g_si_plat.hdc) return;
    SwapBuffers(g_si_plat.hdc);

    if (g_si_plat.target_fps > 0) {
        double target = 1.0 / (double)g_si_plat.target_fps;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double spent = (double)(now.QuadPart - g_si_plat.last_frame_tick) / (double)g_si_plat.qpc_freq;
        double remain = target - spent;
        if (remain > 0.002) {
            Sleep((DWORD)((remain - 0.001) * 1000.0));
        }
    }
}

void si_window_set_size(int width, int height) {
    if (!g_si_plat.hwnd || width <= 0 || height <= 0) return;
    RECT rc = { 0, 0, width, height };
    DWORD style = (DWORD)GetWindowLongA(g_si_plat.hwnd, GWL_STYLE);
    AdjustWindowRect(&rc, style, FALSE);
    SetWindowPos(g_si_plat.hwnd, NULL, 0, 0,
                 rc.right - rc.left, rc.bottom - rc.top,
                 SWP_NOMOVE | SWP_NOZORDER);
    g_si_plat.width = width;
    g_si_plat.height = height;
    if (g_si_plat.hglrc) glViewport(0, 0, width, height);
}

void si_window_set_title(const char* title) {
    if (g_si_plat.hwnd && title) {
        SetWindowTextA(g_si_plat.hwnd, title);
    }
}

void si_window_set_target_fps(int fps) {
    g_si_plat.target_fps = fps;
}

int si_window_get_width(void) {
    return g_si_plat.width;
}

int si_window_get_height(void) {
    return g_si_plat.height;
}

void si_window_set_fullscreen(void) {
    if (!g_si_plat.hwnd) return;
    MONITORINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromWindow(g_si_plat.hwnd, MONITOR_DEFAULTTOPRIMARY);
    if (!GetMonitorInfoA(mon, &mi)) return;

    int fw = (int)(mi.rcMonitor.right  - mi.rcMonitor.left);
    int fh = (int)(mi.rcMonitor.bottom - mi.rcMonitor.top);
    if (fw <= 0 || fh <= 0) return;

    /* Remove title bar, borders, and min/max/close buttons; cover taskbar too */
    SetWindowLongA(g_si_plat.hwnd, GWL_STYLE, (LONG)(WS_POPUP | WS_VISIBLE));
    SetWindowLongA(g_si_plat.hwnd, GWL_EXSTYLE, (LONG)WS_EX_APPWINDOW);
    SetWindowPos(g_si_plat.hwnd, HWND_TOP,
                 mi.rcMonitor.left, mi.rcMonitor.top, fw, fh,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);

    g_si_plat.width         = fw;
    g_si_plat.height        = fh;
    g_si_plat.is_fullscreen = true;
    if (g_si_plat.hglrc) {
        glViewport(0, 0, fw, fh);
    }
}

void si_cursor_set_visible(bool visible) {
    if (g_si_plat.cursor_visible == visible) return;
    g_si_plat.cursor_visible = visible;
    if (visible) {
        while (ShowCursor(TRUE) < 0) {}
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
    } else {
        while (ShowCursor(FALSE) >= 0) {}
        SetCursor(nullptr);
    }
}

void si_cursor_set_locked(bool locked) {
    g_si_plat.cursor_locked = locked;
    if (!g_si_plat.hwnd) return;
    if (locked) {
        RECT rc;
        if (GetClientRect(g_si_plat.hwnd, &rc)) {
            POINT tl = { rc.left, rc.top };
            POINT br = { rc.right, rc.bottom };
            ClientToScreen(g_si_plat.hwnd, &tl);
            ClientToScreen(g_si_plat.hwnd, &br);
            RECT clip = { tl.x, tl.y, br.x, br.y };
            ClipCursor(&clip);

            int cx = g_si_plat.width / 2;
            int cy = g_si_plat.height / 2;
            POINT center = { cx, cy };
            ClientToScreen(g_si_plat.hwnd, &center);
            SetCursorPos(center.x, center.y);
            g_si_plat.mouse_x = (float)cx;
            g_si_plat.mouse_y = (float)cy;
            g_si_plat.mouse_prev_x = (float)cx;
            g_si_plat.mouse_prev_y = (float)cy;
            g_si_plat.mouse_dx = 0.0f;
            g_si_plat.mouse_dy = 0.0f;
        }
    } else {
        ClipCursor(nullptr);
    }
}

void si_app_quit(void) {
    g_si_plat.should_close = true;
}

int si_app_get_fps(void) {
    return g_si_plat.fps;
}
