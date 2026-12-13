/*
 * audio.c - Member C (art/audio)
 * SDL2_mixer sound loading and playback.
 */
#define _CRT_SECURE_NO_WARNINGS

/* art-audio branch needs SDL declarations from game.h. */
#define USE_SDL
#include "game.h"

#include <SDL2/SDL_mixer.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char name[64];
    Mix_Chunk *chunk;
    bool tried;
} SoundEntry;

static SoundEntry sound_cache[32];
static int sound_cache_count = 0;
static bool audio_ready = false;

/* Look up (and lazily load) a sound by name, trying common folders/extensions. */
static Mix_Chunk *load_sound_cached(const char *name) {
    if (!name || !*name) return NULL;

    /* Return cached entry (also caches failed lookups). */
    for (int i = 0; i < sound_cache_count; i++) {
        if (strcmp(sound_cache[i].name, name) == 0) {
            return sound_cache[i].chunk;
        }
    }

    if (sound_cache_count >= (int)(sizeof(sound_cache) / sizeof(sound_cache[0]))) {
        return NULL;
    }

    const char *exts[] = {".wav", ".ogg", ".mp3", ".WAV", ".OGG", ".MP3", ""};
    const char *prefixes[] = {
        "assets/sounds/",
        "assets/audio/",
        "sounds/",
        "audio/",
        "assets/",
        ""
    };

    char path[512];
    Mix_Chunk *chunk = NULL;
    for (int p = 0; p < (int)(sizeof(prefixes) / sizeof(prefixes[0])) && !chunk; p++) {
        for (int e = 0; e < (int)(sizeof(exts) / sizeof(exts[0])) && !chunk; e++) {
            snprintf(path, sizeof(path), "%s%s%s", prefixes[p], name, exts[e]);
            chunk = Mix_LoadWAV(path);
        }
    }
    /* Last resort: treat name as a full path. */
    if (!chunk) {
        chunk = Mix_LoadWAV(name);
    }

    SoundEntry *entry = &sound_cache[sound_cache_count++];
    strncpy(entry->name, name, sizeof(entry->name) - 1);
    entry->name[sizeof(entry->name) - 1] = '\0';
    entry->chunk = chunk;
    entry->tried = true;

    if (!chunk) {
        fprintf(stderr, "[audio] sound not found: %s (%s)\n", name, Mix_GetError());
    }
    return chunk;
}

/* Initialize SDL audio and SDL2_mixer. Safe to call more than once. */
bool audio_init(void) {
    if (audio_ready) return true;

    if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "[audio] SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
            return false;
        }
    }

    int flags = MIX_INIT_OGG | MIX_INIT_MP3;
    int initted = Mix_Init(flags);
    /* Non-fatal if some codecs unavailable; WAV still works without Mix_Init. */
    if ((initted & flags) != flags) {
        fprintf(stderr, "[audio] Mix_Init codecs partial: %s\n", Mix_GetError());
    }

    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0) {
        fprintf(stderr, "[audio] Mix_OpenAudio failed: %s\n", Mix_GetError());
        return false;
    }

    Mix_AllocateChannels(16);
    Mix_Volume(-1, MIX_MAX_VOLUME / 2);
    audio_ready = true;
    printf("[audio] initialized\n");
    return true;
}

/* Play a named sound effect. Initializes audio lazily if needed. */
void play_sound(const char *name) {
    if (!name || !*name) return;
    if (!audio_ready) {
        if (!audio_init()) return;
    }

    Mix_Chunk *chunk = load_sound_cached(name);
    if (!chunk) return;

    if (Mix_PlayChannel(-1, chunk, 0) == -1) {
        fprintf(stderr, "[audio] Mix_PlayChannel failed for %s: %s\n", name, Mix_GetError());
    }
}
