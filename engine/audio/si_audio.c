#include "si_audio.h"
#include "si_vfs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wtype-limits"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
#endif
#define MINIAUDIO_IMPLEMENTATION
#include "third_party/miniaudio.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#define SI_AUDIO_MAX_SOUNDS 32
#define SI_AUDIO_PATH_MAX   128

typedef struct {
    bool           active;
    bool           from_mem;
    char           path[SI_AUDIO_PATH_MAX];
    unsigned char* mem_buf;
    ma_decoder     mem_dec;
    ma_sound       sound;
} SiSoundSlot;

static ma_engine      g_ma_engine;
static bool           g_audio_ready    = false;
static SiSoundSlot    g_sound_pool[SI_AUDIO_MAX_SOUNDS];
static ma_sound       g_current_music;
static ma_decoder     g_music_dec;
static unsigned char* g_music_mem_buf  = nullptr;
static bool           g_music_from_mem = false;
static bool           g_music_loaded   = false;

static float clampf_audio(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static bool file_exists_local(const char* path) {
    if (!path || !path[0]) return false;
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static ma_sound* find_or_load_sound(const char* path) {
    if (!g_audio_ready || !path || !path[0]) return NULL;

    int free_slot = -1;
    for (int i = 0; i < SI_AUDIO_MAX_SOUNDS; i++) {
        if (g_sound_pool[i].active) {
            if (strncmp(g_sound_pool[i].path, path, SI_AUDIO_PATH_MAX) == 0) {
                return &g_sound_pool[i].sound;
            }
        } else if (free_slot < 0) {
            free_slot = i;
        }
    }

    if (free_slot < 0) return nullptr;

    SiSoundSlot* slot = &g_sound_pool[free_slot];
    if (file_exists_local(path)) {
        if (ma_sound_init_from_file(&g_ma_engine, path, 0, nullptr, nullptr, &slot->sound) != MA_SUCCESS) {
            return nullptr;
        }
        slot->from_mem = false;
        slot->mem_buf = nullptr;
    } else {
        size_t sz = 0;
        unsigned char* buf = si_vfs_read_file(path, &sz);
        if (!buf || sz == 0) { free(buf); return nullptr; }
        if (ma_decoder_init_memory(buf, sz, nullptr, &slot->mem_dec) != MA_SUCCESS) {
            free(buf);
            return nullptr;
        }
        if (ma_sound_init_from_data_source(&g_ma_engine, &slot->mem_dec, 0, nullptr, &slot->sound) != MA_SUCCESS) {
            ma_decoder_uninit(&slot->mem_dec);
            free(buf);
            return nullptr;
        }
        slot->from_mem = true;
        slot->mem_buf = buf;
    }

    slot->active = true;
    snprintf(slot->path, SI_AUDIO_PATH_MAX, "%.*s", SI_AUDIO_PATH_MAX - 1, path);
    return &slot->sound;
}

void si_audio_init(void) {
    memset(g_sound_pool, 0, sizeof(g_sound_pool));
    memset(&g_current_music, 0, sizeof(g_current_music));
    g_music_loaded = false;

    if (ma_engine_init(NULL, &g_ma_engine) == MA_SUCCESS) {
        g_audio_ready = true;
    } else {
        g_audio_ready = false;
    }
}

void si_audio_update(void) {
    /* miniaudio streams asynchronously on its own audio thread; nothing to pump */
}

void si_audio_shutdown(void) {
    if (!g_audio_ready) return;

    if (g_music_loaded) {
        ma_sound_uninit(&g_current_music);
        if (g_music_from_mem) {
            ma_decoder_uninit(&g_music_dec);
            free(g_music_mem_buf);
            g_music_mem_buf = nullptr;
            g_music_from_mem = false;
        }
        g_music_loaded = false;
    }

    for (int i = 0; i < SI_AUDIO_MAX_SOUNDS; i++) {
        if (g_sound_pool[i].active) {
            ma_sound_uninit(&g_sound_pool[i].sound);
            if (g_sound_pool[i].from_mem) {
                ma_decoder_uninit(&g_sound_pool[i].mem_dec);
                free(g_sound_pool[i].mem_buf);
                g_sound_pool[i].mem_buf = nullptr;
                g_sound_pool[i].from_mem = false;
            }
            g_sound_pool[i].active = false;
        }
    }

    ma_engine_uninit(&g_ma_engine);
    g_audio_ready = false;
}

void si_audio_play_2d(const char* sound_id, float volume, float pitch) {
    ma_sound* s = find_or_load_sound(sound_id);
    if (!s) {
        printf("[AUDIO 2D] '%s' (vol=%.2f, pitch=%.2f)\n",
               sound_id ? sound_id : "", volume, pitch);
        return;
    }
    ma_sound_set_volume(s, clampf_audio(volume, 0.0f, 1.0f));
    ma_sound_set_pitch(s, pitch > 0.01f ? pitch : 1.0f);
    ma_sound_set_pan(s, 0.0f);
    ma_sound_seek_to_pcm_frame(s, 0);
    ma_sound_start(s);
}

void si_audio_play_3d(const char* sound_id, SiVec3 pos, float volume, SiVec3 listener_pos) {
    ma_sound* s = find_or_load_sound(sound_id);
    if (!s) {
        printf("[AUDIO 3D] '%s' at (%.1f, %.1f, %.1f) vol=%.2f\n",
               sound_id ? sound_id : "", pos.x, pos.y, pos.z, volume);
        return;
    }

    float dx = pos.x - listener_pos.x;
    float dy = pos.y - listener_pos.y;
    float dz = pos.z - listener_pos.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);

    float atten = 1.0f / (1.0f + dist * 0.08f);
    float final_vol = clampf_audio(volume * atten, 0.0f, 1.0f);
    /* miniaudio pan: -1.0 = left, 0.0 = center, +1.0 = right */
    float pan = clampf_audio(dx / 30.0f, -1.0f, 1.0f);

    ma_sound_set_volume(s, final_vol);
    ma_sound_set_pan(s, pan);
    ma_sound_set_pitch(s, 1.0f);
    ma_sound_seek_to_pcm_frame(s, 0);
    ma_sound_start(s);
}

void si_audio_play_music(const char* track_id, float volume, bool loop) {
    if (!g_audio_ready || !track_id || !track_id[0]) {
        printf("[AUDIO MUSIC] '%s' (vol=%.2f, loop=%s)\n",
               track_id ? track_id : "", volume, loop ? "true" : "false");
        return;
    }

    if (g_music_loaded) {
        ma_sound_uninit(&g_current_music);
        if (g_music_from_mem) {
            ma_decoder_uninit(&g_music_dec);
            free(g_music_mem_buf);
            g_music_mem_buf = nullptr;
            g_music_from_mem = false;
        }
        g_music_loaded = false;
    }

    if (file_exists_local(track_id)) {
        if (ma_sound_init_from_file(&g_ma_engine, track_id, MA_SOUND_FLAG_STREAM,
                                    nullptr, nullptr, &g_current_music) != MA_SUCCESS) {
            return;
        }
        g_music_from_mem = false;
    } else {
        size_t sz = 0;
        unsigned char* buf = si_vfs_read_file(track_id, &sz);
        if (!buf || sz == 0) {
            free(buf);
            printf("[AUDIO MUSIC] '%s' (vol=%.2f, loop=%s)\n", track_id, volume, loop ? "true" : "false");
            return;
        }
        if (ma_decoder_init_memory(buf, sz, nullptr, &g_music_dec) != MA_SUCCESS) {
            free(buf);
            return;
        }
        if (ma_sound_init_from_data_source(&g_ma_engine, &g_music_dec, 0, nullptr, &g_current_music) != MA_SUCCESS) {
            ma_decoder_uninit(&g_music_dec);
            free(buf);
            return;
        }
        g_music_mem_buf = buf;
        g_music_from_mem = true;
    }

    ma_sound_set_looping(&g_current_music, loop ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(&g_current_music, clampf_audio(volume, 0.0f, 1.0f));
    ma_sound_start(&g_current_music);
    g_music_loaded = true;
}

void si_audio_stop_music(void) {
    if (g_audio_ready && g_music_loaded) {
        ma_sound_stop(&g_current_music);
        ma_sound_seek_to_pcm_frame(&g_current_music, 0);
    }
}

void si_audio_pause_music(void) {
    if (g_audio_ready && g_music_loaded) {
        ma_sound_stop(&g_current_music);
    }
}

void si_audio_resume_music(void) {
    if (g_audio_ready && g_music_loaded) {
        ma_sound_start(&g_current_music);
    }
}

void si_audio_set_music_volume(float volume) {
    if (g_audio_ready && g_music_loaded) {
        ma_sound_set_volume(&g_current_music, clampf_audio(volume, 0.0f, 1.0f));
    }
}

bool si_audio_is_music_playing(void) {
    if (!g_audio_ready || !g_music_loaded) return false;
    return ma_sound_is_playing(&g_current_music) == MA_TRUE;
}
