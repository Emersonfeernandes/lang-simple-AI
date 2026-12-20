#ifndef SI_ENGINE_RENDERER2D_H
#define SI_ENGINE_RENDERER2D_H

#include "si_common.h"
#include <stdbool.h>

/* Static 2D command queue lifecycle (zero malloc during the game loop) */
void si_renderer2d_begin_queue(void);
void si_renderer2d_flush(void);

/* 2D Camera (pan + zoom) */
void si_camera2d_set(SiVec2 pos, float zoom);

/* Queued 2D drawing commands (rendered after glClear, before SwapBuffers) */
void si_draw_texture(SiHandle tex, float x, float y, SiColor tint);
void si_draw_texture_ex(SiHandle tex, SiVec2 pos, float rotation, float scale, SiColor tint);
void si_draw_texture_rec(SiHandle tex, float src_x, float src_y, float src_w, float src_h,
                         SiVec2 pos, SiColor tint);
void si_draw_texture_pro(SiHandle tex, SiVec2 src_pos, SiVec2 src_size,
                         SiVec2 dst_pos, SiVec2 dst_size, SiColor tint);
void si_draw_rect(float x, float y, float w, float h, SiColor col);
void si_draw_circle(float x, float y, float radius, SiColor col);
void si_draw_line_2d(SiVec2 a, SiVec2 b, float thickness, SiColor col);
void si_draw_text_2d(const char* text, float x, float y, int font_size, SiColor col);

#endif /* SI_ENGINE_RENDERER2D_H */
