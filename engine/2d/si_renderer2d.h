#ifndef SI_ENGINE_RENDERER2D_H
#define SI_ENGINE_RENDERER2D_H

#include "si_common.h"

void si_draw_texture(SiHandle tex, float x, float y, SiColor tint);
void si_draw_texture_ex(SiHandle tex, SiVec2 pos, float rotation, float scale, SiColor tint);
void si_draw_texture_rec(SiHandle tex, float src_x, float src_y, float src_w, float src_h,
                         SiVec2 pos, SiColor tint);
void si_draw_rect(float x, float y, float w, float h, SiColor col);
void si_draw_circle(float x, float y, float radius, SiColor col);

#endif /* SI_ENGINE_RENDERER2D_H */
