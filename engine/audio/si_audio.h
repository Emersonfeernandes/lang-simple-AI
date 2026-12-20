#ifndef SI_ENGINE_AUDIO_H
#define SI_ENGINE_AUDIO_H

#include <stdbool.h>
#include "si_common.h"

/* Initializes the underlying audio device and static sound cache. */
void si_audio_init(void);

/* Pumps active streaming music buffers (call once per frame). */
void si_audio_update(void);

/* Releases all cached sounds/music and closes the audio device. */
void si_audio_shutdown(void);

/* Plays a 2D sound effect by file path (cached in a static pool). */
void si_audio_play_2d(const char* sound_id, float volume, float pitch);

/* Plays a 3D spatialized sound effect attenuated against listener_pos. */
void si_audio_play_3d(const char* sound_id, SiVec3 pos, float volume, SiVec3 listener_pos);

/* Streams background music from disk (replaces any active track). */
void si_audio_play_music(const char* track_id, float volume, bool loop);

/* Stops, pauses, resumes, adjusts volume, or queries the active music stream. */
void si_audio_stop_music(void);
void si_audio_pause_music(void);
void si_audio_resume_music(void);
void si_audio_set_music_volume(float volume);
bool si_audio_is_music_playing(void);

#endif /* SI_ENGINE_AUDIO_H */
