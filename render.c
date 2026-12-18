/*
 * render.c - Member C (art/audio)
 * SDL2 rendering, sprites and animation.
 */

/* art-audio branch needs SDL declarations from game.h. */
#define USE_SDL
#include "game.h"

#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

/* 中文文字需要 SDL2_ttf（內建 5x7 點陣字型只支援 ASCII）。
 * 有定義 USE_TTF 且系統有中文字型時，劇情對話以 TrueType 字型繪製；
 * 否則退回內建點陣字型（中文會顯示成 '?'，不影響遊戲執行）。 */
#ifdef USE_TTF
#include <SDL2/SDL_ttf.h>
#endif

#define BOARD_X 40
#define BOARD_Y 80
#define PANEL_X (BOARD_X + COLS * CELL_W + 10)
#define MAX_SPRITE_FRAMES 4

/* 鏟子按鈕：位置必須與 main.c 的點判完全一致 */
#define SHOVEL_W 120
#define SHOVEL_H 50
#define SHOVEL_X (PANEL_X + (WINDOW_W - PANEL_X - 10 - SHOVEL_W) / 2)
#define SHOVEL_Y (BOARD_Y + 286)

/* ---------- sprite 載入（SDL2_image）---------- */
typedef struct {
    SDL_Texture *frames[MAX_SPRITE_FRAMES];
    int frame_count;
    int w;
    int h;
} SpriteAnim;

static SpriteAnim g_plantSprites[PLANT_COUNT];
static SpriteAnim g_zombieSprites[ZOMBIE_COUNT];
static SpriteAnim g_peaSprite;
static SpriteAnim g_sunSprite;
static bool g_spritesReady = false;
static bool g_spritesInitTried = false;
static SDL_Renderer *g_spritesRenderer = NULL;

/* ===== SDL2_ttf 中文文字支援（可選） ===== */
#ifdef USE_TTF
static TTF_Font *g_ttfFont = NULL;

/* 初始化 TTF：載入系統中文字型（標楷體/微軟正黑體）。
 * 回傳 true 代表可用；失敗時 g_ttfFont 保持 NULL，draw_text 自動退回點陣字型。 */
static bool ttf_init(void) {
    if (g_ttfFont) return true;
    if (TTF_Init() != 0) {
        fprintf(stderr, "[render] TTF_Init failed: %s\n", TTF_GetError());
        return false;
    }
    const char *candidates[] = {
        "C:/Windows/Fonts/msjh.ttc",
        "C:/Windows/Fonts/mingliu.ttc",
        "C:/Windows/Fonts/msjhbd.ttc",
        "C:/Windows/Fonts/simhei.ttf",
        NULL
    };
    for (int i = 0; candidates[i]; i++) {
        g_ttfFont = TTF_OpenFont(candidates[i], 22);
        if (g_ttfFont) break;
    }
    if (!g_ttfFont) {
        fprintf(stderr, "[render] no CJK font found, text will use bitmap font\n");
    }
    return g_ttfFont != NULL;
}

/* 公開初始化函式：main.c 在建立視窗後呼叫一次。
 * 回傳 true 代表中文文字可用（SDL2_ttf + 字型載入成功）。 */
bool render_init(void) {
#ifdef USE_TTF
    return ttf_init();
#else
    return false;
#endif
}

/* ---------- sprite 載入函式 ---------- */
static SDL_Texture *load_texture_file(SDL_Renderer *ren, const char *path) {
    SDL_Texture *tex = IMG_LoadTexture(ren, path);
    return tex; /* NULL = 找不到檔，呼叫端會退回 fallback */
}

static void load_sprite_anim(SDL_Renderer *ren, SpriteAnim *anim, const char *base, int count) {
    anim->frame_count = 0;
    anim->w = 0;
    anim->h = 0;
    for (int i = 0; i < MAX_SPRITE_FRAMES; i++) anim->frames[i] = NULL;
    for (int i = 0; i < count && i < MAX_SPRITE_FRAMES; i++) {
        char path[256];
        snprintf(path, sizeof(path), "assets/images/%s_%d.png", base, i);
        SDL_Texture *tex = load_texture_file(ren, path);
        if (!tex) break;
        anim->frames[anim->frame_count++] = tex;
        if (anim->w == 0) SDL_QueryTexture(tex, NULL, NULL, &anim->w, &anim->h);
    }
}

static void load_sprite_single(SDL_Renderer *ren, SpriteAnim *anim, const char *name) {
    anim->frame_count = 0;
    anim->w = 0;
    anim->h = 0;
    for (int i = 0; i < MAX_SPRITE_FRAMES; i++) anim->frames[i] = NULL;
    char path[256];
    snprintf(path, sizeof(path), "assets/images/%s.png", name);
    SDL_Texture *tex = load_texture_file(ren, path);
    if (tex) {
        anim->frames[0] = tex;
        anim->frame_count = 1;
        SDL_QueryTexture(tex, NULL, NULL, &anim->w, &anim->h);
    }
}

static void ensure_sprites_loaded(SDL_Renderer *ren) {
    if (g_spritesInitTried && g_spritesRenderer == ren) return;
    g_spritesInitTried = true;
    g_spritesRenderer = ren;

    int flags = IMG_INIT_PNG;
    int initted = IMG_Init(flags);
    if ((initted & flags) == 0) {
        fprintf(stderr, "[render] IMG_Init(PNG): %s (will still try loading)\n", IMG_GetError());
    }

    load_sprite_anim(ren, &g_plantSprites[PLANT_SUNFLOWER], "sunflower", 2);
    load_sprite_anim(ren, &g_plantSprites[PLANT_PEA_SHOOTER], "peashooter", 2);
    load_sprite_anim(ren, &g_plantSprites[PLANT_WALL_NUT], "wallnut", 2);
    load_sprite_anim(ren, &g_plantSprites[PLANT_CHERRY_BOMB], "cherrybomb", 2);

    load_sprite_anim(ren, &g_zombieSprites[ZOMBIE_NORMAL], "zombie", 4);
    load_sprite_anim(ren, &g_zombieSprites[ZOMBIE_FLAG], "zombie_flag", 4);
    load_sprite_anim(ren, &g_zombieSprites[ZOMBIE_CONE], "zombie_cone", 4);
    load_sprite_anim(ren, &g_zombieSprites[ZOMBIE_BUCKET], "zombie_bucket", 4);
    load_sprite_anim(ren, &g_zombieSprites[ZOMBIE_BOSS], "zombie_boss", 4);

    load_sprite_single(ren, &g_peaSprite, "pea");
    load_sprite_anim(ren, &g_sunSprite, "sun", 2);

    g_spritesReady = (g_plantSprites[PLANT_SUNFLOWER].frame_count > 0 ||
                      g_zombieSprites[ZOMBIE_NORMAL].frame_count > 0 ||
                      g_sunSprite.frame_count > 0);
    if (g_spritesReady) {
        printf("[render] sprite images loaded from assets/images/\n");
    } else {
        printf("[render] no sprite images found, using primitive fallback\n");
    }
}

static void draw_sprite_frame(SDL_Renderer *ren, const SpriteAnim *anim, int frame, int x, int y, int w, int h) {
    if (!anim || anim->frame_count <= 0) return;
    if (frame < 0) frame = 0;
    SDL_Texture *tex = anim->frames[frame % anim->frame_count];
    if (!tex) return;
    SDL_Rect dst = {x, y, w, h};
    SDL_RenderCopy(ren, tex, NULL, &dst);
}

/* 以 TTF 繪製一行 UTF-8 文字；g_ttfFont 為 NULL 時直接返回（由呼叫端退回點陣字型）。
 * 回傳實際繪製高度（像素），方便多行排版。 */
static int draw_text_ttf(SDL_Renderer *ren, int x, int y, const char *text,
                         int size, SDL_Color col) {
    if (!g_ttfFont || !text) return 0;
    SDL_Color c = { col.r, col.g, col.b, col.a };
    SDL_Surface *surf = TTF_RenderUTF8_Blended(g_ttfFont, text, c);
    if (!surf) return 0;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
    if (tex) {
        SDL_Rect dst = { x, y, surf->w, surf->h };
        SDL_RenderCopy(ren, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
    return surf->h;
}
#endif /* USE_TTF */

/* ---------- small 5x7 text renderer (no SDL_ttf dependency) ---------- */
static const unsigned char FONT5X7[96][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},{0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},
    {0x40,0x40,0x40,0x40,0x40},{0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},
    {0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},
    {0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},
    {0x7F,0x10,0x28,0x44,0x00},{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},
    {0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,0x08},
    {0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},
    {0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},
    {0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},{0x00,0x00,0x7F,0x00,0x00},
    {0x00,0x41,0x36,0x08,0x00},{0x10,0x08,0x08,0x10,0x08},{0x00,0x00,0x00,0x00,0x00}
};

/* Draw one 5x7 glyph scaled up. */
static void draw_char(SDL_Renderer *ren, int x, int y, char c, int scale, SDL_Color col) {
    if (c < 32 || c > 127) c = '?';
    const unsigned char *glyph = FONT5X7[(int)c - 32];
    SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
    for (int colx = 0; colx < 5; colx++) {
        for (int rowy = 0; rowy < 7; rowy++) {
            if (glyph[colx] & (1 << rowy)) {
                SDL_Rect px = {x + colx * scale, y + rowy * scale, scale, scale};
                SDL_RenderFillRect(ren, &px);
            }
        }
    }
}

/* Draw a text string using the built-in bitmap font. */
static void draw_text(SDL_Renderer *ren, int x, int y, const char *text, int scale, SDL_Color col) {
    if (!text) return;
    int cx = x;
    for (const char *p = text; *p; p++) {
        if (*p == '\n') { y += (7 + 2) * scale; cx = x; continue; }
        draw_char(ren, cx, y, *p, scale, col);
        cx += (5 + 1) * scale;
    }
}

/* 計算點陣列文字寬度（每個字元advance=6*scale，最後一字去掉尾部空白） */
static int text_width(const char *s, int scale) {
    int len = 0;
    for (const char *p = s; *p; p++) len++;
    if (len == 0) return 0;
    return len * 6 * scale - scale;
}

/* Filled rectangle helper. */
static void fill_rect(SDL_Renderer *ren, int x, int y, int w, int h, SDL_Color c) {
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren, &r);
}

/* Rectangle outline helper. */
static void draw_rect(SDL_Renderer *ren, int x, int y, int w, int h, SDL_Color c) {
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderDrawRect(ren, &r);
}

/* Filled circle helper. */
static void draw_circle(SDL_Renderer *ren, int cx, int cy, int radius, SDL_Color c) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    for (int dy = -radius; dy <= radius; dy++) {
        int dxlim = (int)sqrtf((float)radius * radius - (float)dy * dy);
        SDL_RenderDrawLine(ren, cx - dxlim, cy + dy, cx + dxlim, cy + dy);
    }
}

/* Build an SDL_Color from RGBA bytes. */
static SDL_Color color_rgba(Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    SDL_Color c = {r, g, b, a};
    return c;
}

/* Color used for each plant type. */
static SDL_Color plant_color(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER: return color_rgba(255, 220, 60, 255);
        case PLANT_PEA_SHOOTER: return color_rgba(90, 220, 90, 255);
        case PLANT_WALL_NUT: return color_rgba(170, 120, 70, 255);
        case PLANT_CHERRY_BOMB: return color_rgba(220, 60, 70, 255);
        default: return color_rgba(200, 200, 200, 255);
    }
}

/* Color used for each zombie type. */
static SDL_Color zombie_color(ZombieType t) {
    switch (t) {
        case ZOMBIE_NORMAL: return color_rgba(120, 170, 120, 255);
        case ZOMBIE_FLAG: return color_rgba(200, 180, 120, 255);
        case ZOMBIE_CONE: return color_rgba(230, 150, 70, 255);
        case ZOMBIE_BUCKET: return color_rgba(170, 170, 200, 255);
        case ZOMBIE_BOSS: return color_rgba(150, 80, 160, 255);
        default: return color_rgba(120, 120, 120, 255);
    }
}

/* Horizontal hp bar（填充色由呼叫端指定：一般殭屍/植物用綠色，Boss 用紅色） */
static void draw_health_bar(SDL_Renderer *ren, int x, int y, int w, int h, int hp, int maxHp, SDL_Color fill) {
    if (maxHp <= 0) maxHp = 1;
    if (hp < 0) hp = 0;
    if (hp > maxHp) hp = maxHp;
    fill_rect(ren, x, y, w, h, color_rgba(40, 40, 40, 255));
    int ww = (int)((float)w * ((float)hp / (float)maxHp));
    fill_rect(ren, x, y, ww, h, fill);
    draw_rect(ren, x, y, w, h, color_rgba(0, 0, 0, 255));
}

/* Draw the lawn grid and right-side panel. */
static void draw_board(SDL_Renderer *ren, Uint32 frameCount) {
    /* background */
    fill_rect(ren, 0, 0, WINDOW_W, WINDOW_H, color_rgba(70, 130, 70, 255));
    fill_rect(ren, 0, 0, WINDOW_W, BOARD_Y - 10, color_rgba(55, 100, 55, 255));

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            SDL_Color cell = ((r + c) % 2 == 0) ? color_rgba(106, 170, 78, 255) : color_rgba(95, 156, 70, 255);
            int x = BOARD_X + c * CELL_W;
            int y = BOARD_Y + r * CELL_H;
            fill_rect(ren, x, y, CELL_W, CELL_H, cell);
            draw_rect(ren, x, y, CELL_W, CELL_H, color_rgba(50, 90, 45, 255));
        }
    }

    /* right panel */
    fill_rect(ren, PANEL_X, BOARD_Y, WINDOW_W - PANEL_X - 10, ROWS * CELL_H, color_rgba(60, 90, 60, 255));
    draw_rect(ren, PANEL_X, BOARD_Y, WINDOW_W - PANEL_X - 10, ROWS * CELL_H, color_rgba(30, 50, 30, 255));

    /* subtle animated highlight */
    int pulse = (int)(sinf(frameCount * 0.05f) * 2.0f);
    draw_rect(ren, BOARD_X - 2 + pulse, BOARD_Y - 2 + pulse, COLS * CELL_W + 4, ROWS * CELL_H + 4, color_rgba(230, 240, 180, 120));
}

/* Display name of each plant. */
static const char *plant_label(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER: return "Sunflower";
        case PLANT_PEA_SHOOTER: return "Pea";
        case PLANT_WALL_NUT: return "WallNut";
        case PLANT_CHERRY_BOMB: return "Cherry";
        default: return "Plant";
    }
}

/* Display name of each zombie. */
static const char *zombie_label(ZombieType t) {
    switch (t) {
        case ZOMBIE_NORMAL: return "Zombie";
        case ZOMBIE_FLAG: return "Flag";
        case ZOMBIE_CONE: return "Cone";
        case ZOMBIE_BUCKET: return "Bucket";
        case ZOMBIE_BOSS: return "BOSS";
        default: return "Zombie";
    }
}

/* Draw one plant with a simple idle animation (primitive fallback). */
static void draw_plant_fallback(SDL_Renderer *ren, const Plant *p, Uint32 frameCount) {
    if (!p || !p->active) return;
    int baseX = BOARD_X + p->col * CELL_W;
    int baseY = BOARD_Y + p->row * CELL_H;
    int cx = baseX + CELL_W / 2;
    int cy = baseY + CELL_H / 2;
    int bob = (int)(sinf((frameCount + p->animFrame * 5) * 0.12f) * 3.0f);
    SDL_Color c = plant_color(p->type);

    /* shadow */
    fill_rect(ren, cx - 18, baseY + CELL_H - 18, 36, 8, color_rgba(0, 0, 0, 60));

    switch (p->type) {
        case PLANT_SUNFLOWER:
            /* petals */
            for (int i = 0; i < 8; i++) {
                float a = (float)i * 0.785398f + frameCount * 0.01f;
                int px = cx + (int)(cosf(a) * 14);
                int py = cy - 8 + bob + (int)(sinf(a) * 14);
                draw_circle(ren, px, py, 7, color_rgba(255, 235, 90, 255));
            }
            draw_circle(ren, cx, cy - 8 + bob, 12, color_rgba(130, 80, 30, 255));
            fill_rect(ren, cx - 3, cy + 2 + bob, 6, 28 - bob, color_rgba(60, 160, 60, 255));
            break;
        case PLANT_PEA_SHOOTER: {
            int recoil = ((p->animFrame % 20) < 4) ? -3 : 0;
            fill_rect(ren, cx - 4, cy + bob, 8, 26 - bob, color_rgba(60, 160, 60, 255));
            draw_circle(ren, cx, cy - 6 + bob, 14, c);
            fill_rect(ren, cx + 8 + recoil, cy - 12 + bob, 18, 12, color_rgba(70, 190, 70, 255));
            draw_circle(ren, cx + 28 + recoil, cy - 6 + bob, 7, color_rgba(90, 240, 90, 255));
            draw_circle(ren, cx - 5, cy - 10 + bob, 3, color_rgba(20, 40, 20, 255));
            break;
        }
        case PLANT_WALL_NUT:
            draw_circle(ren, cx, cy + bob / 2, 24, c);
            draw_circle(ren, cx, cy + bob / 2, 20, color_rgba(190, 140, 90, 255));
            draw_rect(ren, cx - 10, cy - 2 + bob / 2, 6, 3, color_rgba(60, 35, 20, 255));
            draw_rect(ren, cx + 4, cy - 2 + bob / 2, 6, 3, color_rgba(60, 35, 20, 255));
            draw_rect(ren, cx - 4, cy + 8 + bob / 2, 8, 3, color_rgba(60, 35, 20, 255));
            break;
        case PLANT_CHERRY_BOMB: {
            int flash = ((frameCount / 10) % 2 == 0) ? 30 : 0;
            fill_rect(ren, cx - 2, cy - 28 + bob, 4, 12, color_rgba(80, 160, 60, 255));
            draw_circle(ren, cx - 10, cy + bob, 14, color_rgba(220 + flash > 255 ? 255 : 220 + flash, 50, 60, 255));
            draw_circle(ren, cx + 12, cy + 4 + bob, 14, color_rgba(200 + flash > 255 ? 255 : 200 + flash, 45, 55, 255));
            draw_circle(ren, cx - 14, cy - 4 + bob, 4, color_rgba(255, 180, 180, 255));
            break;
        }
        default:
            fill_rect(ren, cx - 15, cy - 15 + bob, 30, 30, c);
            break;
    }

    /* hp bar */
    draw_health_bar(ren, baseX + 10, baseY + 4, CELL_W - 20, 5, p->hp, p->maxHp, color_rgba(80, 220, 90, 255));
}

/* Draw one plant: sprite frame animation when images are available,
 * otherwise the primitive fallback above. */
static void draw_plant(SDL_Renderer *ren, const Plant *p, Uint32 frameCount) {
    if (!p || !p->active) return;
    int baseX = BOARD_X + p->col * CELL_W;
    int baseY = BOARD_Y + p->row * CELL_H;

    const SpriteAnim *anim = (p->type >= 0 && p->type < PLANT_COUNT) ? &g_plantSprites[p->type] : NULL;
    if (anim && anim->frame_count > 0) {
        /* 兩格待機動畫：隨時間與 animFrame 輪播 */
        int frame = ((int)frameCount / 12 + p->animFrame / 6) % anim->frame_count;
        if (p->type == PLANT_PEA_SHOOTER && p->cooldown > 0 && p->cooldown < 10) {
            frame = 1 % anim->frame_count; /* 射擊瞬間切到第二格 */
        } else if (p->type == PLANT_CHERRY_BOMB) {
            frame = ((int)frameCount / 6) % anim->frame_count; /* 引信閃爍加快 */
        }
        draw_sprite_frame(ren, anim, frame, baseX, baseY, CELL_W, CELL_H);
    } else {
        draw_plant_fallback(ren, p, frameCount);
    }

    /* hp bar */
    draw_health_bar(ren, baseX + 10, baseY + 4, CELL_W - 20, 5, p->hp, p->maxHp, color_rgba(80, 220, 90, 255));
}

/* Draw one zombie with walking / eating animation (primitive fallback). */
static void draw_zombie_fallback(SDL_Renderer *ren, const Zombie *z, Uint32 frameCount) {
    if (!z || !z->active) return;
    /* 殭屍存的是棋盤本地座標，繪製時要補上棋盤 X 偏移，
     * 才與植物（同樣加 BOARD_X 繪製）對齊 */
    int baseX = (int)z->x + BOARD_X;
    int baseY = BOARD_Y + z->row * CELL_H;
    int cx = baseX + CELL_W / 2;
    int cy = baseY + CELL_H / 2;
    int wobble = (int)(sinf((frameCount + z->animFrame * 3) * 0.15f) * 3.0f);
    int step = z->eating ? (int)(sinf(frameCount * 0.4f) * 4.0f) : (int)(sinf(frameCount * 0.1f) * 2.0f);
    SDL_Color c = zombie_color(z->type);

    /* shadow */
    fill_rect(ren, cx - 20, baseY + CELL_H - 16, 40, 8, color_rgba(0, 0, 0, 60));

    /* body */
    fill_rect(ren, cx - 12, cy - 10 + wobble, 24, 34, c);
    /* legs */
    fill_rect(ren, cx - 10, cy + 22 + wobble, 8, 18 + step, color_rgba(70, 80, 90, 255));
    fill_rect(ren, cx + 2, cy + 22 + wobble, 8, 18 - step, color_rgba(70, 80, 90, 255));
    /* arms */
    fill_rect(ren, cx - 26 + (z->eating ? step : 0), cy - 4 + wobble, 14, 6, color_rgba(100, 140, 100, 255));
    fill_rect(ren, cx + 12 - (z->eating ? step : 0), cy - 2 + wobble, 14, 6, color_rgba(100, 140, 100, 255));
    /* head */
    draw_circle(ren, cx, cy - 24 + wobble, 14, color_rgba(140, 185, 140, 255));
    /* eyes */
    fill_rect(ren, cx - 8, cy - 28 + wobble, 4, 4, color_rgba(255, 255, 255, 255));
    fill_rect(ren, cx + 3, cy - 28 + wobble, 4, 4, color_rgba(255, 255, 255, 255));
    fill_rect(ren, cx - 7, cy - 27 + wobble, 2, 2, color_rgba(30, 20, 20, 255));
    fill_rect(ren, cx + 4, cy - 27 + wobble, 2, 2, color_rgba(30, 20, 20, 255));
    /* mouth */
    fill_rect(ren, cx - 6, cy - 18 + wobble, 12, 3, color_rgba(60, 30, 30, 255));

    /* accessories */
    if (z->type == ZOMBIE_FLAG) {
        fill_rect(ren, cx + 22, cy - 48 + wobble, 3, 40, color_rgba(180, 180, 180, 255));
        fill_rect(ren, cx + 25, cy - 48 + wobble, 18, 12, color_rgba(220, 60, 60, 255));
    } else if (z->type == ZOMBIE_CONE) {
        /* cone hat */
        SDL_Color cone = color_rgba(235, 140, 40, 255);
        for (int i = 0; i < 16; i++) {
            int half = 14 - i;
            if (half < 2) half = 2;
            SDL_SetRenderDrawColor(ren, cone.r, cone.g, cone.b, 255);
            SDL_RenderDrawLine(ren, cx - half, cy - 38 + wobble + i, cx + half, cy - 38 + wobble + i);
        }
        draw_rect(ren, cx - 14, cy - 24 + wobble, 28, 4, color_rgba(200, 110, 30, 255));
    } else if (z->type == ZOMBIE_BUCKET) {
        fill_rect(ren, cx - 14, cy - 44 + wobble, 28, 18, color_rgba(170, 175, 190, 255));
        draw_rect(ren, cx - 14, cy - 44 + wobble, 28, 18, color_rgba(120, 125, 140, 255));
        fill_rect(ren, cx - 16, cy - 30 + wobble, 32, 4, color_rgba(140, 145, 160, 255));
    } else if (z->type == ZOMBIE_BOSS) {
        /* crown / boss aura */
        fill_rect(ren, cx - 18, cy - 50 + wobble, 36, 10, color_rgba(120, 60, 140, 255));
        fill_rect(ren, cx - 16, cy - 58 + wobble, 6, 10, color_rgba(200, 180, 60, 255));
        fill_rect(ren, cx - 3, cy - 62 + wobble, 6, 14, color_rgba(200, 180, 60, 255));
        fill_rect(ren, cx + 10, cy - 58 + wobble, 6, 10, color_rgba(200, 180, 60, 255));
        draw_rect(ren, cx - 30, cy - 52 + wobble, 60, 90, color_rgba(200, 120, 255, 80));
    }

    /* hp bars */
    draw_health_bar(ren, baseX + 8, baseY + 2, CELL_W - 16, 5, z->hp, z->maxHp,
                    z->isBoss ? color_rgba(230, 60, 50, 255) : color_rgba(80, 220, 90, 255));
    if (z->armorHp > 0) {
        /* 防具條上限改用 objects.c 模板的 armorHp（Cone 160 / 鐵桶 300）。
         * 舊寫法寫死 100/200，防具高於上限時條會永遠顯示滿格，
         * 玩家看不到防具被扣血，誤以為豌豆打不到 */
        const Zombie *tpl = zombie_template(z->type);
        int armorMax = tpl ? tpl->armorHp : z->armorHp;
        if (armorMax < z->armorHp) armorMax = z->armorHp;
        draw_health_bar(ren, baseX + 8, baseY + 9, CELL_W - 16, 4, z->armorHp, armorMax, color_rgba(80, 220, 90, 255));
        /* tint armor bar blueish by overdrawing */
        fill_rect(ren, baseX + 9, baseY + 10, (int)((float)(CELL_W - 18) * ((float)z->armorHp / armorMax)), 2, color_rgba(120, 170, 255, 180));
    }
}

/* Draw one zombie: sprite frame animation when images are available,
 * otherwise the primitive fallback above. */
static void draw_zombie(SDL_Renderer *ren, const Zombie *z, Uint32 frameCount) {
    if (!z || !z->active) return;
    /* 殭屍存的是棋盤本地座標，繪製時要補上棋盤 X 偏移，
     * 才與植物（同樣加 BOARD_X 繪製）對齊 */
    int baseX = (int)z->x + BOARD_X;
    int baseY = BOARD_Y + z->row * CELL_H;

    const SpriteAnim *anim = (z->type >= 0 && z->type < ZOMBIE_COUNT) ? &g_zombieSprites[z->type] : NULL;
    if (anim && anim->frame_count > 0) {
        /* 影格 0-1：走路；2-3：啃食 */
        int walk = ((int)frameCount / 10 + z->animFrame / 4) % 2;
        int eat = 2 + (((int)frameCount / 6 + z->animFrame / 4) % 2);
        int frame = z->eating ? eat : walk;
        if (frame >= anim->frame_count) frame = frame % anim->frame_count;
        draw_sprite_frame(ren, anim, frame, baseX, baseY, CELL_W, CELL_H);
    } else {
        draw_zombie_fallback(ren, z, frameCount);
    }

    /* Boss 專屬標示：閃爍金框＋頭上 BOSS 字樣。
     * 第 1~4 關的 Boss 種類與一般殭屍相同（旗幟/鐵桶/Cone），
     * 沒有這個標示玩家根本分不出來哪隻是 Boss */
    if (z->isBoss) {
        SDL_Color gold = (((int)frameCount / 8) % 2 == 0)
                       ? color_rgba(255, 215, 80, 255)    /* 閃爍：亮金 */
                       : color_rgba(255, 160, 40, 255);   /* 閃爍：深橘 */
        draw_rect(ren, baseX - 2, baseY - 2, CELL_W + 4, CELL_H + 4, gold);
        const char *label = "BOSS";
        int lx = baseX + (CELL_W - text_width(label, 1)) / 2;
        int ly = baseY - 13;
        draw_text(ren, lx + 1, ly + 1, label, 1, color_rgba(20, 20, 20, 255)); /* 陰影 */
        draw_text(ren, lx, ly, label, 1, color_rgba(255, 215, 80, 255));
    }

    /* hp bars */
    draw_health_bar(ren, baseX + 8, baseY + 2, CELL_W - 16, 5, z->hp, z->maxHp,
                    z->isBoss ? color_rgba(230, 60, 50, 255) : color_rgba(80, 220, 90, 255));
    if (z->armorHp > 0) {
        /* 防具條上限改用 objects.c 模板的 armorHp（Cone 160 / 鐵桶 300） */
        const Zombie *tpl = zombie_template(z->type);
        int armorMax = tpl ? tpl->armorHp : z->armorHp;
        if (armorMax < z->armorHp) armorMax = z->armorHp;
        draw_health_bar(ren, baseX + 8, baseY + 9, CELL_W - 16, 4, z->armorHp, armorMax, color_rgba(80, 220, 90, 255));
        /* tint armor bar blueish by overdrawing */
        fill_rect(ren, baseX + 9, baseY + 10, (int)((float)(CELL_W - 18) * ((float)z->armorHp / armorMax)), 2, color_rgba(120, 170, 255, 180));
    }
}

/* Draw every active projectile (pea). */
static void draw_projectiles(SDL_Renderer *ren, const Game *g) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g->projectiles[i];
        if (!p->active) continue;
        int x = (int)p->x + BOARD_X;   /* 補上棋盤 X 偏移，與植物/殭屍同一座標系 */
        int y = (int)p->y + BOARD_Y;   /* 補上棋盤 Y 偏移，子彈才與植物/殭屍同一列 */
        if (g_peaSprite.frame_count > 0) {
            draw_sprite_frame(ren, &g_peaSprite, 0, x - 16, y - 16, 32, 32);
        } else {
            draw_circle(ren, x, y, 7, color_rgba(90, 240, 90, 255));
            draw_circle(ren, x - 2, y - 2, 3, color_rgba(180, 255, 180, 255));
            /* trail */
            fill_rect(ren, x - 16, y - 2, 8, 4, color_rgba(120, 220, 120, 120));
        }
    }
}

/* Draw every active sun with a pulsing glow. */
static void draw_suns(SDL_Renderer *ren, const Game *g) {
    for (int i = 0; i < MAX_SUN; i++) {
        const Sun *s = &g->suns[i];
        if (!s->active) continue;
        /* 陽光存的是棋盤本地座標，繪製時要補上棋盤偏移，
         * 否則會畫到 HUD 區／偏離植物位置 */
        int x = (int)s->x + BOARD_X;
        int y = (int)s->y + BOARD_Y;
        int pulse = (int)(sinf((g->frameCount + i * 7) * 0.1f) * 2.0f);
        if (g_sunSprite.frame_count > 0) {
            int size = 56 + pulse * 2;
            int frame = ((int)g->frameCount / 10 + i) % g_sunSprite.frame_count;
            draw_sprite_frame(ren, &g_sunSprite, frame, x - size / 2, y - size / 2, size, size);
        } else {
            /* rays */
            for (int r = 0; r < 8; r++) {
                float a = r * 0.785398f + g->frameCount * 0.02f;
                int rx = x + (int)(cosf(a) * (16 + pulse));
                int ry = y + (int)(sinf(a) * (16 + pulse));
                SDL_SetRenderDrawColor(ren, 255, 230, 120, 255);
                SDL_RenderDrawLine(ren, x, y, rx, ry);
            }
            draw_circle(ren, x, y, 12 + pulse, color_rgba(255, 225, 80, 255));
            draw_circle(ren, x, y, 8 + pulse / 2, color_rgba(255, 245, 150, 255));
        }
    }
}

/* Draw one seed packet in the right panel. */
static void draw_seed_packet(SDL_Renderer *ren, int x, int y, int w, int h, PlantType t, bool selected, int sunAmount) {
    /* 造價直接取用 logic/objects 的 plant_cost()，避免與資料表不同步 */
    int cost = plant_cost(t);
    if (cost < 0) cost = 0;
    bool affordable = sunAmount >= cost;
    SDL_Color base = plant_color(t);
    if (!affordable) { base.r /= 2; base.g /= 2; base.b /= 2; }
    fill_rect(ren, x, y, w, h, color_rgba(45, 45, 50, 255));
    fill_rect(ren, x + 3, y + 3, w - 6, h - 6, base);
    if (selected) {
        draw_rect(ren, x - 2, y - 2, w + 4, h + 4, color_rgba(255, 255, 120, 255));
        draw_rect(ren, x - 1, y - 1, w + 2, h + 2, color_rgba(255, 255, 120, 255));
    } else {
        draw_rect(ren, x, y, w, h, color_rgba(20, 20, 20, 255));
    }
    draw_text(ren, x + 6, y + 8, plant_label(t), 1, color_rgba(20, 20, 20, 255));
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", cost);
    draw_text(ren, x + 6, y + h - 16, buf, 1, color_rgba(20, 20, 20, 255));
}

/* Draw the top HUD and the seed packet panel. */
static void draw_hud(SDL_Renderer *ren, const Game *g) {
    char buf[128];

    /* top bar */
    fill_rect(ren, 0, 0, WINDOW_W, 70, color_rgba(45, 70, 45, 240));
    draw_text(ren, 16, 10, "Plants vs Zombies", 2, color_rgba(240, 245, 220, 255));

    /* 陽光計數器（咖啡色底＋雙層邊框＋頂部高光，看起來更有立體感；
     * 底寬依數字長度自動調整，三位數／四位數都包得住） */
    snprintf(buf, sizeof(buf), "Sun: %d", g->sun);
    int sunTxtW = text_width(buf, 2);
    int sbX = 16, sbY = 34, sbH = 30;
    int sbW = 34 + sunTxtW + 10;            /* 圖示區＋數字＋右邊留白 */
    int txtX = sbX + 34;
    int iconCx = sbX + 17, iconCy = sbY + sbH / 2;
    /* 底色＋頂部高光（模擬光澤） */
    fill_rect(ren, sbX, sbY, sbW, sbH, color_rgba(92, 76, 34, 255));
    fill_rect(ren, sbX + 2, sbY + 2, sbW - 4, 2, color_rgba(148, 126, 62, 255));
    /* 雙層邊框（外深內淺） */
    draw_rect(ren, sbX, sbY, sbW, sbH, color_rgba(40, 32, 12, 255));
    draw_rect(ren, sbX + 1, sbY + 1, sbW - 2, sbH - 2, color_rgba(150, 130, 70, 255));
    /* 太陽圖示：外圈＋內圈 */
    draw_circle(ren, iconCx, iconCy, 10, color_rgba(255, 198, 60, 255));
    draw_circle(ren, iconCx, iconCy, 7, color_rgba(255, 236, 120, 255));
    /* 數字（垂直置中於底框） */
    draw_text(ren, txtX, sbY + (sbH - 14) / 2, buf, 2, color_rgba(255, 250, 220, 255));

    /* level / state */
    snprintf(buf, sizeof(buf), "Lv %d  Kills %d", g->currentLevel, g->zombiesKilled);
    draw_text(ren, 185, 43, buf, 2, color_rgba(230, 240, 220, 255));

    const char *stateText = "PLAYING";
    if (g->state == STATE_MENU) stateText = "MENU";
    else if (g->state == STATE_STORY) stateText = "STORY";
    else if (g->state == STATE_PAUSED) stateText = "PAUSED";
    else if (g->state == STATE_LEVEL_CLEAR) stateText = "LEVEL CLEAR";
    else if (g->state == STATE_GAME_OVER) stateText = "GAME OVER";
    snprintf(buf, sizeof(buf), "State: %s", stateText);
    draw_text(ren, 435, 43, buf, 2, color_rgba(255, 230, 140, 255));

    /* seed packets（深綠底框，標題與種子欄水平置中） */
    {
        PlantType order[] = {PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB};
        int pktW = 120, pktH = 50, pktGap = 60;

        /* 底框：與右側面板底同寬（140），水平對齊面板 */
        int frameW = WINDOW_W - PANEL_X - 10;   /* 140 */
        int frameX = PANEL_X;
        int frameY = BOARD_Y + 4;               /* 84 */
        int frameH = 266;                        /* 84 → 350，包住標題＋4 張種子欄 */

        /* 底框（深綠底＋淺綠邊）先畫，讓標題與種子欄疊在上面 */
        fill_rect(ren, frameX, frameY, frameW, frameH, color_rgba(35, 55, 35, 210));
        draw_rect(ren, frameX, frameY, frameW, frameH, color_rgba(150, 185, 120, 255));

        /* 標題 "Seeds" 水平置中 */
        const char *title = "Seeds";
        int titleX = frameX + (frameW - text_width(title, 2)) / 2;
        draw_text(ren, titleX, frameY + 6, title, 2, color_rgba(240, 240, 220, 255));

        /* 4 張種子欄：水平置中；垂直位置維持 BOARD_Y+32（與 main.c 點判一致） */
        int pktX = frameX + (frameW - pktW) / 2;
        for (int i = 0; i < 4; i++) {
            draw_seed_packet(ren, pktX, BOARD_Y + 32 + i * pktGap, pktW, pktH,
                             order[i], g->selectedPlant == (int)order[i], g->sun);
        }
    }

    /* 鏟子按鈕（種子框下方；位置與 main.c 點判一致）。
     * 開啟鏟子模式時加黃框高亮，提示玩家「點植物即挖除」 */
    {
        int sx = SHOVEL_X, sy = SHOVEL_Y;
        fill_rect(ren, sx, sy, SHOVEL_W, SHOVEL_H, color_rgba(45, 45, 50, 255));
        fill_rect(ren, sx + 3, sy + 3, SHOVEL_W - 6, SHOVEL_H - 6,
                  g->shovelMode ? color_rgba(205, 145, 75, 255) : color_rgba(140, 95, 55, 255));
        if (g->shovelMode) {
            draw_rect(ren, sx - 2, sy - 2, SHOVEL_W + 4, SHOVEL_H + 4, color_rgba(255, 255, 120, 255));
            draw_rect(ren, sx - 1, sy - 1, SHOVEL_W + 2, SHOVEL_H + 2, color_rgba(255, 255, 120, 255));
        } else {
            draw_rect(ren, sx, sy, SHOVEL_W, SHOVEL_H, color_rgba(20, 20, 20, 255));
        }
        /* 文字水平＋垂直置中於按鈕（點陣字型每字高 7*scale） */
        const char *lbl = "Shovel";
        int tw = text_width(lbl, 2);
        draw_text(ren, sx + (SHOVEL_W - tw) / 2, sy + (SHOVEL_H - 7 * 2) / 2,
                  lbl, 2, color_rgba(30, 20, 10, 255));
    }

    /* controls hint（視窗右下角；深綠框與上方種子框水平對齊：
     * 同左邊 PANEL_X、同寬 140，垂直位置維持原本靠下） */
    int hh = 87;   /* 5 行按鍵說明（含鏟子） */
    int cfx = PANEL_X;                        /* 與種子框同左緣（770） */
    int cfw = WINDOW_W - PANEL_X - 10;        /* 與種子框同寬（140） */
    int cfy = WINDOW_H - 12 - (hh + 16) - 8;  /* 框頂（與原本垂直位置一致） */
    /* 底框（深綠底＋淺綠邊） */
    fill_rect(ren, cfx, cfy, cfw, hh + 16, color_rgba(35, 55, 35, 210));
    draw_rect(ren, cfx, cfy, cfw, hh + 16, color_rgba(150, 185, 120, 255));
    /* 標題（水平置中於底框） */
    int frameCenterX = cfx + cfw / 2;
    const char *ctrlTitle = "CONTROLS";
    draw_text(ren, frameCenterX - text_width(ctrlTitle, 1) / 2, cfy + 8, ctrlTitle, 1, color_rgba(255, 245, 180, 255));
    /* 按鍵行：拆成「按鍵欄＋說明欄」兩欄，按鍵靠左、說明對齊同一欄。
     * 先算最寬按鍵與最寬說明，讓整塊水平置中於底框。 */
    const char *ctrlKeys[]  = {"LMB", "RMB", "1-4", "P", "Shovel"};
    const char *ctrlDescs[] = {"Plant", "Cancel", "Seed", "Pause", "Dig"};
    int keyColW = 0, descColW = 0;
    for (int i = 0; i < 5; i++) {
        int wk = text_width(ctrlKeys[i], 1);
        int wd = text_width(ctrlDescs[i], 1);
        if (wk > keyColW) keyColW = wk;
        if (wd > descColW) descColW = wd;
    }
    int gap = 10;                                   /* 按鍵與說明的間距 */
    int blockW = keyColW + gap + descColW;          /* 整塊寬度 */
    int lineLeftX = cfx + (cfw - blockW) / 2;       /* 整塊水平置中 */
    int descX = lineLeftX + keyColW + gap;          /* 說明欄固定左緣 */
    for (int i = 0; i < 5; i++) {
        int ly = cfy + 8 + 18 + i * 13;
        draw_text(ren, lineLeftX, ly, ctrlKeys[i], 1, color_rgba(225, 235, 215, 255));
        draw_text(ren, descX, ly, ctrlDescs[i], 1, color_rgba(225, 235, 215, 255));
    }
}

/* Dim the screen and show a centered message box. */
static void draw_overlay(SDL_Renderer *ren, const char *title, const char *line1, const char *line2) {
    /* dim */
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    fill_rect(ren, 0, 0, WINDOW_W, WINDOW_H, color_rgba(0, 0, 0, 140));
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);

    int boxW = 520;
    int boxH = 180;
    int x = (WINDOW_W - boxW) / 2;
    int y = (WINDOW_H - boxH) / 2;
    fill_rect(ren, x, y, boxW, boxH, color_rgba(35, 55, 35, 240));
    draw_rect(ren, x, y, boxW, boxH, color_rgba(220, 230, 180, 255));
    draw_rect(ren, x + 2, y + 2, boxW - 4, boxH - 4, color_rgba(120, 160, 100, 255));

    draw_text(ren, x + 30, y + 28, title, 3, color_rgba(255, 245, 180, 255));
    if (line1) draw_text(ren, x + 30, y + 86, line1, 2, color_rgba(235, 240, 225, 255));
    if (line2) draw_text(ren, x + 30, y + 120, line2, 2, color_rgba(220, 235, 200, 255));
}

/* Draw a story dialogue box using the current story state.
 * Shows speaker, current line, progress, and a boss banner when applicable.
 * Uses SDL2_ttf when available so Chinese text renders correctly. */
static void draw_story_overlay(SDL_Renderer *ren, const Game *g) {
    const char *speaker = story_speaker();
    const char *text    = story_text();
    int idx   = story_line_index();
    int count = story_line_count();
    bool boss = story_is_boss_phase();

    /* dim */
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    fill_rect(ren, 0, 0, WINDOW_W, WINDOW_H, color_rgba(0, 0, 0, 150));
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);

    int boxW = 640;
    int boxH = 200;
    int x = (WINDOW_W - boxW) / 2;
    int y = (WINDOW_H - boxH) / 2;

    /* box colour: reddish for boss phase, green otherwise */
    SDL_Color boxCol = boss ? color_rgba(70, 30, 40, 245)
                            : color_rgba(35, 55, 35, 245);
    SDL_Color edgeCol = boss ? color_rgba(240, 150, 150, 255)
                             : color_rgba(220, 230, 180, 255);
    fill_rect(ren, x, y, boxW, boxH, boxCol);
    draw_rect(ren, x, y, boxW, boxH, edgeCol);
    draw_rect(ren, x + 2, y + 2, boxW - 4, boxH - 4, edgeCol);

#ifdef USE_TTF
    if (g_ttfFont) {
        /* title: level name or boss name */
        char title[96];
        if (boss) {
            const char *bn = story_boss_name();
            snprintf(title, sizeof(title), "BOSS: %s", bn ? bn : "???");
        } else {
            snprintf(title, sizeof(title), "Level %d", g->currentLevel);
        }
        draw_text_ttf(ren, x + 24, y + 16, title, 26,
                      boss ? color_rgba(255, 170, 170, 255)
                           : color_rgba(255, 245, 180, 255));

        /* speaker */
        if (speaker) {
            draw_text_ttf(ren, x + 24, y + 56, speaker, 22,
                          color_rgba(180, 220, 255, 255));
        }
        /* dialogue text */
        if (text) {
            draw_text_ttf(ren, x + 24, y + 92, text, 22,
                          color_rgba(240, 245, 230, 255));
        }
        /* progress + hint */
        char prog[64];
        snprintf(prog, sizeof(prog), "%d / %d", idx + 1, count);
        draw_text_ttf(ren, x + 24, y + boxH - 34, prog, 18,
                      color_rgba(200, 210, 190, 255));
        draw_text_ttf(ren, x + 150, y + boxH - 34, "CLICK to continue", 18,
                      color_rgba(255, 230, 140, 255));
        return;
    }
#endif

    /* fallback: bitmap font (Chinese shows as '?') */
    char title[64];
    if (boss) {
        const char *bn = story_boss_name();
        snprintf(title, sizeof(title), "BOSS: %s", bn ? bn : "???");
    } else {
        snprintf(title, sizeof(title), "Level %d story", g->currentLevel);
    }
    draw_text(ren, x + 30, y + 24, title, 2, color_rgba(255, 245, 180, 255));
    if (speaker) draw_text(ren, x + 30, y + 70, speaker, 2, color_rgba(180, 220, 255, 255));
    if (text)    draw_text(ren, x + 30, y + 104, text, 2, color_rgba(240, 245, 230, 255));
    char prog[64];
    snprintf(prog, sizeof(prog), "%d / %d  CLICK to continue", idx + 1, count);
    draw_text(ren, x + 30, y + boxH - 30, prog, 1, color_rgba(255, 230, 140, 255));
}

/* Draw one frame of the game. Called from the game loop. */
void render(Game *g, SDL_Renderer *ren) {
    if (!g || !ren) return;

    ensure_sprites_loaded(ren);
    draw_board(ren, g->frameCount);

    /* plants */
    for (int i = 0; i < MAX_PLANTS; i++) {
        draw_plant(ren, &g->plants[i], g->frameCount);
    }

    /* projectiles */
    draw_projectiles(ren, g);

    /* zombies */
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        draw_zombie(ren, &g->zombies[i], g->frameCount);
    }

    /* suns */
    draw_suns(ren, g);

    /* HUD */
    draw_hud(ren, g);

    /* 暫時的提示訊息（如「陽光不足」「格子已佔用」），畫面下方置中顯示約 2 秒 */
    if (g->noticeTimer > 0 && g->notice[0] != '\0') {
        int tw = (int)strlen(g->notice) * 12;   /* scale=2 時每字約 12px 寬 */
        int bx = (WINDOW_W - tw - 24) / 2;
        int by = WINDOW_H - 42;
        fill_rect(ren, bx, by, tw + 24, 30, color_rgba(30, 30, 30, 235));
        draw_rect(ren, bx, by, tw + 24, 30, color_rgba(255, 220, 100, 255));
        draw_text(ren, bx + 12, by + 8, g->notice, 2, color_rgba(255, 240, 180, 255));
    }

    /* state overlays */
    if (g->state == STATE_MENU) {
        draw_overlay(ren, "PVZ - Main Menu", "Click or press ENTER to start", NULL);
    } else if (g->state == STATE_STORY) {
        draw_story_overlay(ren, g);
    } else if (g->state == STATE_PAUSED) {
        draw_overlay(ren, "Paused", "Click or press P to resume", "Take a breath.");
    } else if (g->state == STATE_LEVEL_CLEAR) {
        char line[64];
        snprintf(line, sizeof(line), "Level %d cleared! Kills: %d", g->currentLevel, g->zombiesKilled);
        draw_overlay(ren, "Level Clear", line, "Click or press ENTER for next level");
    } else if (g->state == STATE_GAME_OVER) {
        draw_overlay(ren, "Game Over", "The zombies ate your brains!", "Click or press R to retry");
    } else if (g->state == STATE_GAME_CLEAR) {
        draw_overlay(ren, "You Win!", "All 5 levels cleared!", "Click or press R to play again");
    }

    /* 注意：這裡不呼叫 SDL_RenderPresent。
     * 主迴圈（main.c）在 render() 之後才 present，
     * 並用 SDL_RenderSetLogicalSize 統一處理縮放與滑鼠座標換算。 */
}
