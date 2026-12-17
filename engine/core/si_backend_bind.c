#include "si_backend_bind.h"
#include "si_window.h"
#include "../input/si_input.h"
#include "../resources/si_resources.h"
#include "../2d/si_renderer2d.h"
#include "../3d/si_renderer3d.h"
#include "../audio/si_audio.h"
#include "../graphics/si_shader.h"

void si_engine_attach_gfx_backend(SiEngineContext* ctx) {
    if (!ctx) return;

    SiGfxBackend b;
    b.window_set_size              = si_window_set_size;
    b.window_set_title             = si_window_set_title;
    b.input_mouse_wheel            = si_input_mouse_wheel;
    b.input_gamepad_available      = si_input_gamepad_available;
    b.input_gamepad_button_pressed = si_input_gamepad_button_pressed;
    b.input_gamepad_axis           = si_input_gamepad_axis;
    b.image_load                   = si_image_load;
    b.image_unload                 = si_image_unload;
    b.texture_load                 = si_texture_load;
    b.texture_from_image           = si_texture_load_from_image;
    b.texture_unload               = si_texture_unload;
    b.draw_texture                 = si_draw_texture;
    b.draw_texture_ex              = si_draw_texture_ex;
    b.draw_rect                    = si_draw_rect;
    b.draw_circle                  = si_draw_circle;
    b.model_load                   = si_model_load;
    b.model_unload                 = si_model_unload;
    b.model_draw                   = si_model_draw;
    b.model_draw_ex                = si_model_draw_ex;
    b.anim_load                    = si_anim_load;
    b.anim_unload                  = si_anim_unload;
    b.anim_update                  = si_anim_update;
    b.anim_is_valid                = si_anim_is_model_valid;
    b.audio_play_2d                = si_audio_play_2d;
    b.audio_play_3d                = si_audio_play_3d;
    b.audio_play_music             = si_audio_play_music;
    b.audio_stop_music             = si_audio_stop_music;
    b.shader_load                  = si_shader_load;
    b.shader_unload                = si_shader_unload;
    b.shader_begin                 = si_shader_begin;
    b.shader_end                   = si_shader_end;
    b.shader_set_float             = si_shader_set_float;
    b.shader_set_vec3              = si_shader_set_vec3;

    ctx->gfx = b;
}
