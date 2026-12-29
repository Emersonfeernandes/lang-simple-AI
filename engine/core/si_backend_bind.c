#include "si_backend_bind.h"
#include "si_window.h"
#include "../input/si_input.h"
#include "../resources/si_resources.h"
#include "../2d/si_renderer2d.h"
#include "../3d/si_renderer3d.h"
#include "../audio/si_audio.h"
#include "../graphics/si_renderer.h"
#include "../graphics/si_shader.h"

void si_engine_attach_gfx_backend(SiEngineContext* ctx) {
    if (!ctx) return;

    SiGfxBackend b;
    b.window_set_size              = si_window_set_size;
    b.window_set_title             = si_window_set_title;
    b.window_get_width             = si_window_get_width;
    b.window_get_height            = si_window_get_height;
    b.window_get_full              = si_window_set_fullscreen;
    b.window_clear                 = si_renderer_set_clear_color;
    b.scene_set_mode_2d            = si_renderer_set_mode_2d;
    b.camera2d_set                 = si_camera2d_set;
    b.light_set_dir                = si_light_set_dir;
    b.light_set_ambient            = si_light_set_ambient;
    b.fog_set                      = si_fog_set;
    b.cursor_set_visible           = si_cursor_set_visible;
    b.cursor_set_locked            = si_cursor_set_locked;
    b.input_mouse_delta            = si_input_mouse_delta;
    b.app_quit                     = si_app_quit;
    b.app_get_fps                  = si_app_get_fps;
    b.app_set_target_fps           = si_window_set_target_fps;
    b.input_mouse_wheel            = si_input_mouse_wheel;
    b.input_gamepad_available      = si_input_gamepad_available;
    b.input_gamepad_button_pressed = si_input_gamepad_button_pressed;
    b.input_gamepad_axis           = si_input_gamepad_axis;
    b.image_load                   = si_image_load;
    b.image_unload                 = si_image_unload;
    b.texture_load                 = si_texture_load;
    b.texture_from_image           = si_texture_load_from_image;
    b.texture_unload               = si_texture_unload;
    b.texture_set_filter           = si_texture_set_filter;
    b.texture_get_size             = si_texture_get_size;
    b.draw_texture                 = si_draw_texture;
    b.draw_texture_ex              = si_draw_texture_ex;
    b.draw_texture_rec             = si_draw_texture_rec;
    b.draw_texture_pro             = si_draw_texture_pro;
    b.draw_rect                    = si_draw_rect;
    b.draw_circle                  = si_draw_circle;
    b.draw_line_2d                 = si_draw_line_2d;
    b.draw_text_2d                 = si_draw_text_2d;
    b.model_load                   = si_model_load;
    b.model_load_obj               = si_model_load_obj;
    b.model_unload                 = si_model_unload;
    b.model_draw                   = si_model_draw;
    b.model_draw_ex                = si_model_draw_ex;
    b.model_ground_height          = si_model_ground_height;
    b.anim_load                    = si_anim_load;
    b.anim_unload                  = si_anim_unload;
    b.anim_update                  = si_anim_update;
    b.anim_update_blend            = si_anim_update_blend;
    b.anim_get_frame_count         = si_anim_get_frame_count;
    b.anim_is_valid                = si_anim_is_model_valid;
    b.audio_play_2d                = si_audio_play_2d;
    b.audio_play_3d                = si_audio_play_3d;
    b.audio_play_music             = si_audio_play_music;
    b.audio_stop_music             = si_audio_stop_music;
    b.audio_pause_music            = si_audio_pause_music;
    b.audio_resume_music           = si_audio_resume_music;
    b.audio_set_music_volume       = si_audio_set_music_volume;
    b.audio_is_music_playing       = si_audio_is_music_playing;
    b.shader_load                  = si_shader_load;
    b.shader_unload                = si_shader_unload;
    b.shader_begin                 = si_shader_begin;
    b.shader_end                   = si_shader_end;
    b.shader_set_float             = si_shader_set_float;
    b.shader_set_vec3              = si_shader_set_vec3;

    ctx->gfx = b;
}
