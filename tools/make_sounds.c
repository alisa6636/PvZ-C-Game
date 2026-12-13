/*
 * make_sounds.c - 產生遊戲用的簡單合成音效（WAV 檔）。
 *
 * 純 C（不依賴 SDL），16-bit 單聲道 PCM @ 44100 Hz。
 * 在倉庫根目錄編譯並執行：
 *   cl /utf-8 tools\make_sounds.c /Fe:tools\make_sounds.exe
 *   tools\make_sounds.exe
 *
 * 會產生 assets\sounds\{sun,select,plant,story,start,clear}.wav
 * 這些是「佔位」音效，之後可以換成正式錄音。
 */
#include <stdio.h>
#include <math.h>
#include <direct.h>   /* _mkdir (MSVC) */

#define SR 44100
#define PI 3.14159265358979323846

#define MAX_SAMPLES (SR * 4)   /* 4 秒緩衝區已足夠 */

/* 寫入 16-bit 單聲道 WAV 檔。成功回傳 1。 */
static int write_wav(const char *path, const short *buf, int n) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "[make_sounds] cannot open %s\n", path); return 0; }

    unsigned int data_len = (unsigned int)n * 2u;
    unsigned int riff_len = data_len + 36u;
    unsigned int fmt_len  = 16u;
    unsigned int rate     = SR;
    unsigned int byterate = SR * 2u;               /* mono * 16-bit */
    unsigned short fmt_tag = 1u, channels = 1u, block_align = 2u, bits = 16u;

    fwrite("RIFF", 1, 4, f); fwrite(&riff_len, 4, 1, f); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); fwrite(&fmt_len, 4, 1, f);
    fwrite(&fmt_tag, 2, 1, f); fwrite(&channels, 2, 1, f);
    fwrite(&rate, 4, 1, f); fwrite(&byterate, 4, 1, f);
    fwrite(&block_align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data_len, 4, 1, f);
    fwrite(buf, 2, (size_t)n, f);
    fclose(f);
    printf("[make_sounds] %s  (%.2f sec)\n", path, (double)n / SR);
    return 1;
}

/* 附加一個正弦音調到緩衝區：短 attack + 線性衰減到 0（避免爆音）。 */
static void add_tone(short *buf, int *pos, int cap, double freq, double dur, double vol) {
    int n = (int)(dur * SR);
    double attack = 0.004;               /* 4 ms attack */
    for (int i = 0; i < n; i++) {
        if (*pos >= cap) return;
        double t = (double)i / SR;
        double env;
        if (t < attack) env = t / attack;
        else            env = 1.0 - (t - attack) / (dur - attack);
        if (env < 0.0) env = 0.0;
        double s = vol * env * sin(2.0 * PI * freq * t);
        buf[(*pos)++] = (short)(s * 32767.0);
    }
}

int main(void) {
    static short buf[MAX_SAMPLES];
    int pos;

    /* 建立輸出目錄（已存在則忽略錯誤） */
    _mkdir("assets");
    _mkdir("assets/sounds");

    /* --- sun：陽光收集，明亮兩音符 "ching" --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 987.8, 0.06, 0.45);    /* B5 */
    add_tone(buf, &pos, MAX_SAMPLES, 1318.5, 0.16, 0.45);   /* E6 */
    write_wav("assets/sounds/sun.wav", buf, pos);

    /* --- select：選取植物，短音 --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 660.0, 0.06, 0.35);
    write_wav("assets/sounds/select.wav", buf, pos);

    /* --- plant：種植，低音 "咚" --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 165.0, 0.11, 0.55);
    write_wav("assets/sounds/plant.wav", buf, pos);

    /* --- story：劇情推進，柔和短音 --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 523.3, 0.07, 0.30);
    write_wav("assets/sounds/story.wav", buf, pos);

    /* --- start：遊戲開始，上行琶音 C5-E5-G5-C6 --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 523.3, 0.08, 0.40);
    add_tone(buf, &pos, MAX_SAMPLES, 659.3, 0.08, 0.40);
    add_tone(buf, &pos, MAX_SAMPLES, 784.0, 0.08, 0.40);
    add_tone(buf, &pos, MAX_SAMPLES, 1046.5, 0.14, 0.40);
    write_wav("assets/sounds/start.wav", buf, pos);

    /* --- clear：過關，fanfare G4-C5-E5-G5 --- */
    pos = 0;
    add_tone(buf, &pos, MAX_SAMPLES, 392.0, 0.11, 0.45);
    add_tone(buf, &pos, MAX_SAMPLES, 523.3, 0.11, 0.45);
    add_tone(buf, &pos, MAX_SAMPLES, 659.3, 0.11, 0.45);
    add_tone(buf, &pos, MAX_SAMPLES, 784.0, 0.22, 0.45);
    write_wav("assets/sounds/clear.wav", buf, pos);

    printf("[make_sounds] done.\n");
    return 0;
}
