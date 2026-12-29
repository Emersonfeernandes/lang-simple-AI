#ifndef SI_ENGINE_RENDERER3D_H
#define SI_ENGINE_RENDERER3D_H

#include "si_common.h"
#include <stdbool.h>

/* Static 3D model draw queue (flushed inside 3D camera pass, zero malloc) */
void si_renderer3d_begin_queue(void);
void si_renderer3d_set_frustum(const float view_proj[16]);
void si_renderer3d_render_shadow_pass(SiVec3 focus, SiVec3 light_dir);
void si_renderer3d_draw_ground_shadow(SiVec3 focus);
void si_renderer3d_flush(void);

void si_model_draw(SiHandle model, SiVec3 pos, float scale, SiColor tint);
void si_model_draw_ex(SiHandle model, SiVec3 pos, SiVec3 rot_axis, float rot_angle,
                      SiVec3 scale, SiColor tint);

/* 3D Skeletal Animation */
void si_anim_update(SiHandle model, SiHandle anim_set, int anim_idx, int frame);
void si_anim_update_blend(SiHandle model,
                          SiHandle anim_a, int idx_a, int frame_a,
                          SiHandle anim_b, int idx_b, int frame_b,
                          float alpha);
void si_anim_update_bones(SiHandle model, SiHandle anim_set, int anim_idx, int frame);
bool si_anim_is_model_valid(SiHandle model, SiHandle anim_set, int anim_idx);

#endif /* SI_ENGINE_RENDERER3D_H */
