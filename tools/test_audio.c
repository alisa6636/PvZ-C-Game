/*
 * test_audio.c - 驗證音效系統：audio_init() 與 6 個 WAV 檔能否被載入。
 * 純測試，不進遊戲迴圈。編譯：
 *   cl /utf-8 tools\test_audio.c audio.c /I"%INC_DIR%" \
 *      /link SDL2.lib SDL2_mixer.lib /Fe:tools\test_audio.exe
 */
#define USE_SDL
#include "game.h"
#include <SDL2/SDL_mixer.h>
#include <stdio.h>

int main(void) {
    if (!audio_init()) {
        printf("FAIL: audio_init returned false\n");
        return 1;
    }

    const char *names[] = {"sun", "select", "plant", "story", "start", "clear"};
    int fail = 0;
    for (int i = 0; i < 6; i++) {
        char path[256];
        snprintf(path, sizeof(path), "assets/sounds/%s.wav", names[i]);
        Mix_Chunk *c = Mix_LoadWAV(path);
        if (c) {
            printf("OK: loaded %s\n", names[i]);
            Mix_FreeChunk(c);
        } else {
            printf("FAIL: could not load %s (%s)\n", names[i], Mix_GetError());
            fail = 1;
        }
    }

    Mix_CloseAudio();
    printf(fail ? "RESULT: FAIL\n" : "RESULT: ALL OK\n");
    return fail;
}
