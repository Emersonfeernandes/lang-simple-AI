#ifndef SI_ENGINE_WINDOW_H
#define SI_ENGINE_WINDOW_H

#include <stdbool.h>

/* Encapsulated window lifecycle (zero raylib.h exposure) */
void si_window_init(int width, int height, const char* title);
void si_window_close(void);
bool si_window_should_close(void);
void si_window_set_size(int width, int height);
void si_window_set_title(const char* title);
void si_window_set_target_fps(int fps);
int  si_window_get_width(void);
int  si_window_get_height(void);
void si_window_set_fullscreen(void);

/* Cursor & Application lifecycle */
void si_cursor_set_visible(bool visible);
void si_cursor_set_locked(bool locked);
void si_app_quit(void);
int  si_app_get_fps(void);

#endif /* SI_ENGINE_WINDOW_H */
