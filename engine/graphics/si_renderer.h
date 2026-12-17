#ifndef SI_ENGINE_RENDERER_H
#define SI_ENGINE_RENDERER_H

#include "si_common.h"
#include "si_stdlib.h"

void si_renderer_begin_frame(SiColor clear_color);
void si_renderer_end_frame(void);
void si_renderer_render_engine_3d(SiEngineContext* engine);
void si_renderer_draw_text(const char* text, int x, int y, int font_size, SiColor col);
void si_renderer_draw_fps(int x, int y);

#endif /* SI_ENGINE_RENDERER_H */
