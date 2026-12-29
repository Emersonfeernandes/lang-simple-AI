#ifndef SI_ENGINE_RESOURCES_H
#define SI_ENGINE_RESOURCES_H

#include "si_common.h"
#include <stdbool.h>

#define SI_MAX_IMAGES    64
#define SI_MAX_TEXTURES  256
#define SI_MAX_MODELS    64
#define SI_MAX_ANIM_SETS 32

/* Static pool lifecycle (zero malloc during the game loop) */
void     si_resources_init(void);
void     si_resources_shutdown(void);

/* Images (CPU-side) */
SiHandle si_image_load(const char* filepath);
void     si_image_unload(SiHandle handle);
bool     si_image_is_valid(SiHandle handle);

/* Textures (GPU-side) */
SiHandle si_texture_load(const char* filepath);
SiHandle si_texture_load_from_image(SiHandle image_handle);
void     si_texture_unload(SiHandle handle);
bool     si_texture_is_valid(SiHandle handle);
void     si_texture_set_filter(SiHandle handle, bool pixel_art);
SiVec2   si_texture_get_size(SiHandle handle);

/* 3D Models */
SiHandle si_model_load(const char* filepath);
SiHandle si_model_load_obj(const char* obj_path, const char* mtl_path);
SiHandle si_model_load_cube(float w, float h, float d);
void     si_model_unload(SiHandle handle);
bool     si_model_is_valid(SiHandle handle);
float    si_model_ground_height(SiHandle handle, SiVec3 world_pos, SiVec3 model_pos, SiVec3 model_scale);

/* 3D Skeletal Animations */
SiHandle si_anim_load(const char* filepath);
void     si_anim_unload(SiHandle handle);
bool     si_anim_is_valid(SiHandle handle);
int      si_anim_get_count(SiHandle handle);
int      si_anim_get_frame_count(SiHandle handle, int anim_idx);

#endif /* SI_ENGINE_RESOURCES_H */
