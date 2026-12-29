#ifndef SI_ENGINE_RENDERER_H
#define SI_ENGINE_RENDERER_H

#include "si_common.h"
#include "si_stdlib.h"

void    si_renderer_begin_frame(SiColor clear_color);
void    si_renderer_end_frame(void);
void    si_renderer_render_engine_3d(SiEngineContext* engine);
void    si_renderer_draw_text(const char* text, int x, int y, int font_size, SiColor col);
void    si_renderer_draw_fps(int x, int y);

/* Scene appearance, 2D-only mode & 3D directional/ambient lighting */
void    si_renderer_set_clear_color(SiColor col);
SiColor si_renderer_get_clear_color(void);
void    si_renderer_set_mode_2d(bool enabled);
bool    si_renderer_is_mode_2d(void);
void    si_light_set_dir(SiVec3 dir, SiColor col, float intensity);
SiVec3  si_light_get_dir(void);
SiColor si_light_get_diffuse(void);
void    si_light_set_ambient(SiColor col);
void    si_fog_set(SiColor col, float density);

#endif /* SI_ENGINE_RENDERER_H */
