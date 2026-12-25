/* Tower Toppler - Nebulus
 *
 * Minimal SDL2_mixer compatible layer for the Sailfish OS port.
 * The Sailfish SDK target does not ship SDL2_mixer, so the few Mix_*
 * functions used by soundsys.cc/sound.cc are implemented here on top of
 * plain SDL2 audio for both music and effects.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef SDL_MIXER_SHIM_H
#define SDL_MIXER_SHIM_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MIX_DEFAULT_FORMAT     AUDIO_S16LSB
#define MIX_DEFAULT_FREQUENCY  22050
#define MIX_MAX_VOLUME         128

typedef enum {
    MIX_NO_FADING,
    MIX_FADING_OUT,
    MIX_FADING_IN
} Mix_Fading;

typedef struct Mix_Chunk {
    int allocated;
    Uint8 *abuf;
    Uint32 alen;
    Uint8 volume;
} Mix_Chunk;

typedef Mix_Chunk Mix_Music;

int  Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunks);
void Mix_CloseAudio(void);

int  Mix_Playing(int channel);
int  Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops);
void Mix_HaltChannel(int channel);
void Mix_Volume(int channel, int volume);

Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *src, int freesrc);
void Mix_FreeChunk(Mix_Chunk *chunk);


Mix_Music *Mix_LoadMUS(const char *file);
int  Mix_PlayMusic(Mix_Music *music, int loops);
void Mix_FadeOutMusic(int ms);
Mix_Fading Mix_FadingMusic(void);
void Mix_VolumeMusic(int volume);

#ifdef __cplusplus
}
#endif

#endif /* SDL_MIXER_SHIM_H */