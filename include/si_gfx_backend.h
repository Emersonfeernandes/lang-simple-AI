#ifndef SI_GFX_BACKEND_H
#define SI_GFX_BACKEND_H

#include "si_common.h"
#include <stdbool.h>

/*
 * Pluggable Graphics, Window, Input, Resource, 2D, and 3D Backend vtable.
 * Keeps the Simple core (compiler, VM, stdlib, headless CLI) 100% decoupled
 * from raylib.h while allowing motor_si (or any host engine) to bind real
 * implementations with zero malloc in the game loop.
 */
typedef struct {
    /* Window & Scene 2D/3D Controls */
    void     (*window_set_size)(int w, int h);
    void     (*window_set_title)(const char* title);
    int      (*window_get_width)(void);
    int      (*window_get_height)(void);
    void     (*window_get_full)(void);
    void     (*window_clear)(SiColor col);
    void     (*scene_set_mode_2d)(bool enabled);
    void     (*camera2d_set)(SiVec2 pos, float zoom);
    void     (*light_set_dir)(SiVec3 dir, SiColor col, float intensity);
    void     (*light_set_ambient)(SiColor col);
    void     (*fog_set)(SiColor col, float density);

    /* Cursor & Application Lifecycle */
    void     (*cursor_set_visible)(bool visible);
    void     (*cursor_set_locked)(bool locked);
    SiVec2   (*input_mouse_delta)(void);
    void     (*app_quit)(void);
    int      (*app_get_fps)(void);
    void     (*app_set_target_fps)(int fps);

    /* Extended Input (mouse wheel & gamepad) */
    float    (*input_mouse_wheel)(void);
    bool     (*input_gamepad_available)(int pad);
    bool     (*input_gamepad_button_pressed)(int pad, int btn);
    float    (*input_gamepad_axis)(int pad, int axis);

    /* Resources (generational handles) */
    SiHandle (*image_load)(const char* path);
    void     (*image_unload)(SiHandle h);
    SiHandle (*texture_load)(const char* path);
    SiHandle (*texture_from_image)(SiHandle img);
    void     (*texture_unload)(SiHandle h);
    void     (*texture_set_filter)(SiHandle h, bool pixel_art);
    SiVec2   (*texture_get_size)(SiHandle h);

    /* 2D Drawing (queued) */
    void     (*draw_texture)(SiHandle tex, float x, float y, SiColor tint);
    void     (*draw_texture_ex)(SiHandle tex, SiVec2 pos, float rot, float scale, SiColor tint);
    void     (*draw_texture_rec)(SiHandle tex, float sx, float sy, float sw, float sh, SiVec2 pos, SiColor tint);
    void     (*draw_texture_pro)(SiHandle tex, SiVec2 src_pos, SiVec2 src_size, SiVec2 dst_pos, SiVec2 dst_size, SiColor tint);
    void     (*draw_rect)(float x, float y, float w, float h, SiColor col);
    void     (*draw_circle)(float x, float y, float radius, SiColor col);
    void     (*draw_line_2d)(SiVec2 a, SiVec2 b, float thickness, SiColor col);
    void     (*draw_text_2d)(const char* text, float x, float y, int size, SiColor col);

    /* 3D Models & Skeletal Animation */
    SiHandle (*model_load)(const char* path);
    SiHandle (*model_load_obj)(const char* obj_path, const char* mtl_path);
    void     (*model_unload)(SiHandle h);
    void     (*model_draw)(SiHandle mdl, SiVec3 pos, float scale, SiColor tint);
    void     (*model_draw_ex)(SiHandle mdl, SiVec3 pos, SiVec3 axis, float angle, SiVec3 scale, SiColor tint);
    float    (*model_ground_height)(SiHandle mdl, SiVec3 world_pos, SiVec3 model_pos, SiVec3 model_scale);
    SiHandle (*anim_load)(const char* path);
    void     (*anim_unload)(SiHandle h);
    void     (*anim_update)(SiHandle mdl, SiHandle anim, int anim_idx, int frame);
    void     (*anim_update_blend)(SiHandle mdl, SiHandle anim_a, int idx_a, int frame_a,
                                  SiHandle anim_b, int idx_b, int frame_b, float alpha);
    int      (*anim_get_frame_count)(SiHandle anim, int anim_idx);
    bool     (*anim_is_valid)(SiHandle mdl, SiHandle anim, int anim_idx);

    /* Audio */
    void     (*audio_play_2d)(const char* sound_id, float volume, float pitch);
    void     (*audio_play_3d)(const char* sound_id, SiVec3 pos, float volume, SiVec3 listener_pos);
    void     (*audio_play_music)(const char* track_id, float volume, bool loop);
    void     (*audio_stop_music)(void);
    void     (*audio_pause_music)(void);
    void     (*audio_resume_music)(void);
    void     (*audio_set_music_volume)(float volume);
    bool     (*audio_is_music_playing)(void);

    /* GLSL Shaders */
    SiHandle (*shader_load)(const char* vert_path, const char* frag_path);
    void     (*shader_unload)(SiHandle h);
    void     (*shader_begin)(SiHandle h);
    void     (*shader_end)(void);
    void     (*shader_set_float)(SiHandle h, const char* uniform_name, float value);
    void     (*shader_set_vec3)(SiHandle h, const char* uniform_name, SiVec3 value);
} SiGfxBackend;

#endif /* SI_GFX_BACKEND_H */
