/* Tower Toppler - Nebulus
 *
 * Minimal SDL2_mixer compatible layer for the Sailfish OS port.
 * Implements the handful of Mix_* functions used by the game on top of
 * plain SDL2 audio. WAV sound effects are converted once at load time to
 * the format of the opened audio device. Music has a dedicated channel.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "SDL_mixer.h"

#include <stdlib.h>
#include <string.h>

#define SHIM_CHANNELS 8
static SDL_AudioDeviceID shim_device = 0;
static SDL_AudioSpec shim_devspec;
static bool shim_opened = false;

typedef struct {
  Mix_Chunk *chunk;
  int playing;
  int loops;    /* -1: infinite, 0: none, n: remaining loops */
  Uint32 pos;   /* byte position inside chunk->abuf */
  int volume;   /* 0 .. MIX_MAX_VOLUME */
} shim_channel;

// The last channel is reserved for music, even when all effects are busy.
static shim_channel shim_chans[SHIM_CHANNELS + 1];
static shim_channel &musicChannel = shim_chans[SHIM_CHANNELS];
static int fadeFrames, fadeRemaining;

struct AudioLock {
  AudioLock() { if (shim_device) SDL_LockAudioDevice(shim_device); }
  ~AudioLock() { if (shim_device) SDL_UnlockAudioDevice(shim_device); }
};

static void shim_callback(void *, Uint8 *stream, int len)
{
  memset(stream, 0, len);
  for (auto &ch : shim_chans) {
    if (!ch.playing) continue;
    int volume = ch.volume;
    if (&ch == &musicChannel && fadeRemaining) {
      volume = volume * fadeRemaining / fadeFrames;
      fadeRemaining = SDL_max(0, fadeRemaining - len / (2 * shim_devspec.channels));
      if (!fadeRemaining) ch.playing = 0;
    }
    int offset = 0;
    while (offset < len) {
      Uint32 size = SDL_min(Uint32(len - offset), ch.chunk->alen - ch.pos);
      SDL_MixAudioFormat(stream + offset, ch.chunk->abuf + ch.pos,
                         shim_devspec.format, size, volume);
      offset += size;
      ch.pos += size;
      if (ch.pos == ch.chunk->alen) {
        if (!ch.loops) {
          ch.playing = 0;
          break;
        }
        if (ch.loops > 0) --ch.loops;
        ch.pos = 0;
      }
    }
  }
}

int Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunks)
{
  if (shim_opened)
    return 0;

  SDL_AudioSpec want, obtained;
  memset(&want, 0, sizeof(want));
  want.freq = (frequency > 0) ? frequency : MIX_DEFAULT_FREQUENCY;
  want.format = (format > 0) ? format : MIX_DEFAULT_FORMAT;
  want.channels = (channels > 0) ? channels : 2;
  want.samples = (chunks > 0) ? chunks : 1024;
  want.callback = shim_callback;

  shim_device = SDL_OpenAudioDevice(nullptr, 0, &want, &obtained, 0);
  if (shim_device == 0)
    return -1;

  shim_devspec = obtained;
  shim_opened = true;
  SDL_PauseAudioDevice(shim_device, 0);
  return 0;
}

void Mix_CloseAudio(void)
{
  if (!shim_opened)
    return;

  SDL_CloseAudioDevice(shim_device);
  shim_device = 0;
  shim_opened = false;
  memset(shim_chans, 0, sizeof(shim_chans));
}

int Mix_Playing(int channel)
{
  AudioLock lock;
  if (channel == -1) {
    for (int i = 0; i < SHIM_CHANNELS; i++)
      if (shim_chans[i].playing)
        return 1;
    return 0;
  }
  if (channel < 0 || channel >= SHIM_CHANNELS)
    return 0;
  return shim_chans[channel].playing;
}

int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops)
{
  AudioLock lock;
  if (!chunk || !chunk->abuf || !shim_opened)
    return -1;

  int idx;
  if (channel >= 0 && channel < SHIM_CHANNELS) {
    idx = channel;
  } else {
    idx = -1;
    for (int i = 0; i < SHIM_CHANNELS; i++) {
      if (!shim_chans[i].playing) { idx = i; break; }
    }
    if (idx < 0) {
      /* steal the channel which played the largest fraction */
      idx = 0;
      double best = -1.0;
      for (int i = 0; i < SHIM_CHANNELS; i++) {
        double p = (shim_chans[i].chunk && shim_chans[i].chunk->alen)
                     ? (double)shim_chans[i].pos / shim_chans[i].chunk->alen : 0.0;
        if (p > best) { best = p; idx = i; }
      }
    }
  }

  shim_chans[idx].chunk = chunk;
  shim_chans[idx].playing = 1;
  shim_chans[idx].loops = loops;
  shim_chans[idx].pos = 0;
  shim_chans[idx].volume = chunk->volume ? chunk->volume : MIX_MAX_VOLUME;
  return idx;
}

void Mix_HaltChannel(int channel)
{
  AudioLock lock;
  if (channel >= 0 && channel < SHIM_CHANNELS)
    shim_chans[channel].playing = 0;
}

void Mix_Volume(int channel, int volume)
{
  AudioLock lock;
  if (volume < 0) volume = 0;
  if (volume > MIX_MAX_VOLUME) volume = MIX_MAX_VOLUME;

  if (channel == -1) {
    for (int i = 0; i < SHIM_CHANNELS; i++)
      shim_chans[i].volume = volume;
  } else if (channel >= 0 && channel < SHIM_CHANNELS) {
    shim_chans[channel].volume = volume;
  }
}

Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *src, int freesrc)
{
  SDL_AudioSpec sspec;
  Uint8 *sbuf = NULL;
  Uint32 slen = 0;

  if (!SDL_LoadWAV_RW(src, freesrc, &sspec, &sbuf, &slen))
    return NULL;

  SDL_AudioCVT cvt;
  if (!shim_opened || !slen ||
      SDL_BuildAudioCVT(&cvt, sspec.format, sspec.channels, sspec.freq,
                        shim_devspec.format, shim_devspec.channels, shim_devspec.freq) < 0 ||
      slen > Uint32(SDL_MAX_SINT32 / cvt.len_mult)) {
    SDL_FreeWAV(sbuf);
    return nullptr;
  }
  cvt.len = slen;
  cvt.buf = (Uint8 *)malloc(slen * cvt.len_mult);
  if (cvt.buf) memcpy(cvt.buf, sbuf, slen);
  SDL_FreeWAV(sbuf);
  if (!cvt.buf || SDL_ConvertAudio(&cvt) < 0 || !cvt.len_cvt) {
    free(cvt.buf);
    return nullptr;
  }
  Uint8 *dbuf = cvt.buf;
  Uint32 dlen = cvt.len_cvt;

  Mix_Chunk *chunk = (Mix_Chunk *)calloc(1, sizeof(Mix_Chunk));
  if (!chunk) {
    free(dbuf);
    return NULL;
  }

  chunk->allocated = 1;
  chunk->abuf = dbuf;
  chunk->alen = dlen;
  chunk->volume = MIX_MAX_VOLUME;
  return chunk;
}

void Mix_FreeChunk(Mix_Chunk *chunk)
{
  if (!chunk)
    return;
  if (chunk->allocated && chunk->abuf)
    free(chunk->abuf);
  free(chunk);
}

Mix_Music *Mix_LoadMUS(const char *file)
{
  SDL_RWops *src = SDL_RWFromFile(file, "rb");
  return src ? Mix_LoadWAV_RW(src, 1) : nullptr;
}

int Mix_PlayMusic(Mix_Music *music, int loops)
{
  if (!shim_opened || !music) return -1;
  AudioLock lock;
  fadeRemaining = 0;
  musicChannel = {music, 1, loops, 0, MIX_MAX_VOLUME};
  return 0;
}

void Mix_FadeOutMusic(int ms)
{
  AudioLock lock;
  fadeFrames = fadeRemaining = musicChannel.playing ? ms * shim_devspec.freq / 1000 : 0;
  if (!fadeRemaining) musicChannel.playing = 0;
}

Mix_Fading Mix_FadingMusic(void)
{
  AudioLock lock;
  return fadeRemaining ? MIX_FADING_OUT : MIX_NO_FADING;
}

void Mix_VolumeMusic(int volume)
{
  AudioLock lock;
  musicChannel.volume = SDL_clamp(volume, 0, MIX_MAX_VOLUME);
}
