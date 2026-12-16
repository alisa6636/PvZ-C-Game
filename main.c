/*
 * main.c - 遊戲進入點（整合分支 integration）
 *
 * 責任：
 * - 初始化 SDL2（視窗、算繪器）與音效（audio_init）
 * - 主迴圈：60 FPS，依 Game.state 分派輸入與更新
 * - 輸入處理：滑鼠種植物/收陽光、鍵盤選植物/暫停/推進劇情
 * - 呼叫 render() 繪製每一幀
 *
 * 本檔依賴 SDL2，編譯時需定義 USE_SDL 並連結 SDL2 / SDL2_mixer / SDL2_ttf。
 */
#define USE_SDL
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

/* 除錯記錄：把滑鼠點擊的原始座標／換算後座標／狀態寫到 debug.log，
 * 方便診斷「點不到／種錯位」的問題。座標換算已驗證正常，預設關閉；
 * 若日後又出現點擊問題，把 DEBUG_LOG 改回 1 即可重新記錄。 */
#define DEBUG_LOG 0
#if DEBUG_LOG
static void debug_log(const char *fmt, ...) {
    FILE *f = fopen("debug.log", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}
#else
static void debug_log(const char *fmt, ...) { (void)fmt; }
#endif

/* 棋盤/面板座標（與 render.c 保持一致） */
#define BOARD_X 40
#define BOARD_Y 80
#define PANEL_X (BOARD_X + COLS * CELL_W + 10)

/* 種子包在右側面板的排列（與 render.c draw_hud 相同順序） */
static const PlantType seed_order[] = {
    PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB
};
#define SEED_COUNT ((int)(sizeof(seed_order) / sizeof(seed_order[0])))
#define SEED_W 120
#define SEED_H 50
#define SEED_GAP 60
#define SEED_TOP (BOARD_Y + 32)   /* 與 render.c 的 sy 起算一致 */
/* 種子欄水平置中於右側面板（面板寬 140，種子欄寬 120 → 左右各留 10） */
#define SEED_X (PANEL_X + (WINDOW_W - PANEL_X - 10 - SEED_W) / 2)

/* 鏟子按鈕：右側面板、種子框（BOARD_Y+4 起、高 266）下方留 16px 間距。
 * 位置必須與 render.c 的繪製完全一致，否則點不到 */
#define SHOVEL_W 120
#define SHOVEL_H 50
#define SHOVEL_X (PANEL_X + (WINDOW_W - PANEL_X - 10 - SHOVEL_W) / 2)
#define SHOVEL_Y (BOARD_Y + 286)

/* 滑鼠左鍵點到種子包：回傳選中的植物，沒點到回傳 PLANT_NONE */
static PlantType seed_packet_at(int mx, int my) {
    for (int i = 0; i < SEED_COUNT; i++) {
        int x = SEED_X;
        int y = SEED_TOP + i * SEED_GAP;
        if (mx >= x && mx < x + SEED_W && my >= y && my < y + SEED_H) {
            return seed_order[i];
        }
    }
    return PLANT_NONE;
}

/* 計算「置中留黑邊」的目的地矩形：把 WINDOW_W x WINDOW_H 的遊戲畫面
 * 等比縮放並置中貼到 wWin x wH 的視窗（兩側或上下留黑邊）。
 * 繪製（SDL_RenderCopy 貼圖）與滑鼠換算都用這同一個矩形，保證一致。 */
static SDL_Rect letterbox_rect(int wWin, int wH) {
    SDL_Rect r;
    float sx = (float)wWin / (float)WINDOW_W;
    float sy = (float)wH / (float)WINDOW_H;
    float scale = (sy < sx) ? sy : sx;   /* 取較小比例，才能完整塞進視窗 */
    if (scale <= 0.0f) scale = 1.0f;
    r.w = (int)((float)WINDOW_W * scale);
    r.h = (int)((float)WINDOW_H * scale);
    r.x = (wWin - r.w) / 2;
    r.y = (wH - r.h) / 2;
    return r;
}

/* 把「視窗實體像素座標」換算回「邏輯座標（WINDOW_W x WINDOW_H）」。
 * 用與繪製完全相同的 letterbox_rect 公式反推，因此「看得到的位置」
 * 與「點得到的位置」必然一致（不再依賴 SDL_RenderSetLogicalSize）。 */
static void window_to_logical(SDL_Window *win, int winX, int winY,
                              int *outX, int *outY) {
    int wWin = 0, wH = 0;
    SDL_GetWindowSize(win, &wWin, &wH);
    SDL_Rect r = letterbox_rect(wWin, wH);
    float scale = (r.w > 0) ? (float)r.w / (float)WINDOW_W : 1.0f;
    *outX = (int)((float)(winX - r.x) / scale);
    *outY = (int)((float)(winY - r.y) / scale);
}

/* 處理 STATE_PLAYING / STATE_PAUSED 下的滑鼠左鍵 */
static void handle_left_click(Game *g, int mx, int my) {
    debug_log("click: state=%d mx=%d my=%d selected=%d sun=%d",
              (int)g->state, mx, my, g->selectedPlant, g->sun);

    /* 1. 先檢查是否點到陽光（收陽光優先）
     * 陽光存的是棋盤本地座標，滑鼠的視窗座標要先減掉棋盤偏移 */
#if DEBUG_LOG
    /* 除錯：記錄點擊當下所有活躍陽光的位置，比對滑鼠座標是否真的點到 */
    for (int i = 0; i < MAX_SUN; i++) {
        if (g->suns[i].active) {
            debug_log("  sun[%d] board=(%d,%d) screen=(%d,%d) value=%d sky=%d",
                      i, (int)g->suns[i].x, (int)g->suns[i].y,
                      (int)g->suns[i].x + BOARD_X, (int)g->suns[i].y + BOARD_Y,
                      g->suns[i].value, g->suns[i].fromSky);
        }
    }
#endif
    if (collect_sun_at(g, mx - BOARD_X, my - BOARD_Y)) {
        debug_log("  -> collected sun");
        play_sound("sun");
        return;
    }

    /* 2. 點到種子包 → 選取植物（同時關掉鏟子模式，兩者互斥） */
    PlantType picked = seed_packet_at(mx, my);
    if (picked != PLANT_NONE) {
        g->selectedPlant = (int)picked;
        g->shovelMode = false;
        debug_log("  -> selected plant %d", (int)picked);
        play_sound("select");
        return;
    }

    /* 2b. 點到鏟子按鈕 → 切換鏟子模式 */
    if (mx >= SHOVEL_X && mx < SHOVEL_X + SHOVEL_W &&
        my >= SHOVEL_Y && my < SHOVEL_Y + SHOVEL_H) {
        g->shovelMode = !g->shovelMode;
        if (g->shovelMode) g->selectedPlant = PLANT_NONE;
        debug_log("  -> shovelMode=%d", g->shovelMode);
        play_sound("select");
        return;
    }

    /* 3. 點到棋盤：鏟子模式挖除植物；否則種下選中的植物 */
    if (g->shovelMode || g->selectedPlant != PLANT_NONE) {
        int bx = mx - BOARD_X;
        int by = my - BOARD_Y;
        /* 先確認點在棋盤「右下方」範圍內，再做整數除法。
         * C 的負數除法會往 0 截斷（例如 -36/80 = 0），若不先擋掉，
         * 點棋盤左側／上方的黑邊也會被誤判成 col=0 / row=0。 */
        if (bx >= 0 && by >= 0) {
            int col = bx / CELL_W;
            int row = by / CELL_H;
            debug_log("  -> board click col=%d row=%d", col, row);
            if (col >= 0 && col < COLS && row >= 0 && row < ROWS) {
                if (g->shovelMode) {
                    if (remove_plant(g, row, col)) {
                        debug_log("  -> dug out plant");
                        play_sound("plant");
                    }
                } else {
                    int before = g->sun;
                    place_plant(g, (PlantType)g->selectedPlant, row, col);
                    if (g->sun != before) {
                        debug_log("  -> planted OK");
                        play_sound("plant");
                    } else {
                        debug_log("  -> plant FAILED (notice=%s)", g->notice);
                    }
                }
            }
        }
    }
}

/* 處理滑鼠右鍵：取消目前選取的植物與鏟子模式 */
static void handle_right_click(Game *g) {
    g->selectedPlant = PLANT_NONE;
    g->shovelMode = false;
}

/* 處理 STATE_STORY 的鍵盤：SPACE/ENTER 推進對話 */
static void handle_story_key(Game *g, SDL_Keycode key) {
    if (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        if (!story_next(g)) {
            /* 對話播完：若是最後一句且為 Boss 段落，logic 下一幀會生成 Boss */
            play_sound("story");
        } else {
            play_sound("story");
        }
    }
}

/* 處理 STATE_MENU 的鍵盤：ENTER 開始第 1 關 */
static void handle_menu_key(Game *g, SDL_Keycode key) {
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        load_level(g, 1);
        show_story(g, 1);
        play_sound("start");
    }
}

/* 處理 STATE_LEVEL_CLEAR 的鍵盤：ENTER 進入下一關 */
static void handle_level_clear_key(Game *g, SDL_Keycode key) {
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        int next = g->currentLevel + 1;
        if (next_level(g)) {
            /* 成功進入下一關：播放開場劇情 */
            show_story(g, next);
            play_sound("clear");
        }
        /* next_level 回傳 false 代表全破，state 已被設為 STATE_GAME_CLEAR */
    }
}

/* 處理 STATE_GAME_OVER / STATE_GAME_CLEAR 的鍵盤：R 重新開始 */
static void handle_restart_key(Game *g, SDL_Keycode key) {
    if (key == SDLK_r) {
        game_init(g);
        load_level(g, 1);
        show_story(g, 1);
        play_sound("start");
    }
}

/* 處理滑鼠左／右鍵：依目前狀態分派，讓「所有畫面」都能用滑鼠操作。
 * 非遊戲中的狀態，左鍵等同按下對應的按鍵（選單=ENTER、劇情=SPACE、
 * 過關=ENTER、失敗/全破=R），避免玩家誤以為「點不到」。 */
static void handle_mouse_button(Game *g, Uint8 button, int mx, int my) {
    debug_log("mouse: button=%d state=%d lx=%d ly=%d", (int)button, (int)g->state, mx, my);
    switch (g->state) {
        case STATE_MENU:
            /* 左鍵＝開始遊戲（同 ENTER） */
            if (button == SDL_BUTTON_LEFT) handle_menu_key(g, SDLK_RETURN);
            break;
        case STATE_STORY:
            /* 左鍵＝推進劇情（同 SPACE） */
            if (button == SDL_BUTTON_LEFT) handle_story_key(g, SDLK_SPACE);
            break;
        case STATE_PAUSED:
            /* 左鍵＝繼續遊戲（同 P） */
            if (button == SDL_BUTTON_LEFT) toggle_pause(g);
            break;
        case STATE_PLAYING:
            if (button == SDL_BUTTON_LEFT) {
                handle_left_click(g, mx, my);
            } else if (button == SDL_BUTTON_RIGHT) {
                handle_right_click(g);
            }
            break;
        case STATE_LEVEL_CLEAR:
            /* 左鍵＝進入下一關（同 ENTER） */
            if (button == SDL_BUTTON_LEFT) handle_level_clear_key(g, SDLK_RETURN);
            break;
        case STATE_GAME_OVER:
        case STATE_GAME_CLEAR:
            /* 左鍵＝重新開始（同 R） */
            if (button == SDL_BUTTON_LEFT) handle_restart_key(g, SDLK_r);
            break;
        default:
            break;
    }
}

/* 主迴圈：每幀處理輸入、更新邏輯、繪製 */
static void run_loop(Game *g, SDL_Window *win, SDL_Renderer *ren, SDL_Texture *gameTex) {
    bool running = true;
    Uint32 frameMs = 1000 / FPS;
    Uint32 tick = SDL_GetTicks();

    while (running) {
        Uint32 frameStart = SDL_GetTicks();

        /* --- 輸入 --- */
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
                break;
            }
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                /* F 鍵：全螢幕／視窗化切換（任何狀態都可用） */
                if (k == SDLK_f) {
                    Uint32 flags = SDL_GetWindowFlags(win);
                    SDL_SetWindowFullscreen(win,
                        (flags & SDL_WINDOW_FULLSCREEN) ? 0
                                                        : SDL_WINDOW_FULLSCREEN_DESKTOP);
                }
                switch (g->state) {
                    case STATE_MENU:
                        handle_menu_key(g, k);
                        break;
                    case STATE_STORY:
                        handle_story_key(g, k);
                        break;
                    case STATE_PLAYING:
                    case STATE_PAUSED:
                        if (k == SDLK_p) {
                            toggle_pause(g);
                        } else if (k >= SDLK_1 && k <= SDLK_4) {
                            int idx = k - SDLK_1;
                            if (idx < SEED_COUNT) {
                                g->selectedPlant = (int)seed_order[idx];
                                play_sound("select");
                            }
                        } else if (k == SDLK_ESCAPE) {
                            running = false;
                        }
                        break;
                    case STATE_LEVEL_CLEAR:
                        handle_level_clear_key(g, k);
                        break;
                    case STATE_GAME_OVER:
                    case STATE_GAME_CLEAR:
                        handle_restart_key(g, k);
                        break;
                }
            }
            if (e.type == SDL_MOUSEBUTTONDOWN) {
                /* 全螢幕時滑鼠座標是實體像素，先換算回邏輯座標 */
                int lx = 0, ly = 0;
                window_to_logical(win, e.button.x, e.button.y, &lx, &ly);
#if DEBUG_LOG
                /* 除錯：記錄原始實體座標與視窗大小，驗證全螢幕換算是否正確 */
                int wW = 0, wH = 0;
                SDL_GetWindowSize(win, &wW, &wH);
                debug_log("raw: phys=(%d,%d) win=%dx%d -> logical=(%d,%d)",
                          e.button.x, e.button.y, wW, wH, lx, ly);
#endif
                handle_mouse_button(g, e.button.button, lx, ly);
            }
            if (e.type == SDL_MOUSEMOTION) {
                /* 滑鼠左鍵按住拖曳時，掃過陽光即可收集（不用逐一點擊）。
                 * 這裡只收陽光，不會誤觸選植物／種植（那些只在按下的瞬間處理）。 */
                if ((e.motion.state & SDL_BUTTON_LMASK) &&
                    g->state == STATE_PLAYING) {
                    int lx = 0, ly = 0;
                    window_to_logical(win, e.motion.x, e.motion.y, &lx, &ly);
                    if (collect_sun_at(g, lx - BOARD_X, ly - BOARD_Y)) {
                        play_sound("sun");
                    }
                }
            }
        }

        /* --- 更新 --- */
        if (g->state == STATE_PLAYING) {
            update_playing(g);
        }

        /* --- 繪製 --- */
        /* 第一步：把遊戲畫到離線 920x600 貼圖（邏輯座標，不用管視窗大小） */
        if (SDL_SetRenderTarget(ren, gameTex) != 0) {
            fprintf(stderr, "[main] SDL_SetRenderTarget failed: %s\n", SDL_GetError());
            running = false;
            break;
        }
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        render(g, ren);

        /* 第二步：把貼圖等比縮放、置中貼回視窗（留黑邊）。
         * 目的地的 letterbox_rect 與滑鼠換算 window_to_logical 用同一個
         * 公式，所以「看得到的位置」與「點得到的位置」必然一致。 */
        SDL_SetRenderTarget(ren, NULL);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        int wW = 0, wH = 0;
        SDL_GetWindowSize(win, &wW, &wH);
        SDL_Rect dst = letterbox_rect(wW, wH);
        SDL_RenderCopy(ren, gameTex, NULL, &dst);
        SDL_RenderPresent(ren);

        /* --- 影格率限制 --- */
        Uint32 elapsed = SDL_GetTicks() - frameStart;
        if (elapsed < frameMs) {
            SDL_Delay(frameMs - elapsed);
        }
        (void)tick;
    }
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    /* 初始化 SDL2 視窗與算繪器 */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "[main] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* 預設全螢幕（桌面解析度、無邊框全螢幕，Alt-Tab 比獨佔模式快）；
     * 遊戲中可按 F 鍵在全螢幕／視窗化之間切換 */
    SDL_Window *win = SDL_CreateWindow(
        "Plants vs Zombies (C/SDL2)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WINDOW_W, WINDOW_H,
        SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) {
        fprintf(stderr, "[main] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    /* SDL_RENDERER_TARGETTEXTURE：允許把畫面畫到「離線貼圖」再貼回視窗，
     * 這是 letterbox（留黑邊）置中繪製的基礎；缺這個旗標時
     * SDL_SetRenderTarget 會失敗，畫面會全黑。 */
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
                                           SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!ren) {
        ren = SDL_CreateRenderer(win, -1,
                                 SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    }
    if (!ren) {
        fprintf(stderr, "[main] SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    /* 離線貼圖：遊戲一律畫在 920x600 的貼圖上（邏輯座標），
     * 再等比縮放、置中貼到視窗（兩側或上下留黑邊）。
     * 滑鼠換算用同一個 letterbox_rect 公式，保證「看得到的位置」
     * 與「點得到的位置」完全一致（不依賴 SDL_RenderSetLogicalSize）。 */
    SDL_Texture *gameTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_TARGET,
                                             WINDOW_W, WINDOW_H);
    if (!gameTex) {
        fprintf(stderr, "[main] SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    /* 初始化音效（失敗不影響遊戲，只是無聲音） */
    audio_init();

    /* 初始化渲染（SDL2_ttf 中文字型；失敗則退回點陣字型） */
    render_init();

    /* 初始化遊戲狀態並進入主迴圈 */
    Game g;
    game_init(&g);

    printf("[main] game started, window %dx%d\n", WINDOW_W, WINDOW_H);
    run_loop(&g, win, ren, gameTex);

    /* 清理 */
    SDL_DestroyTexture(gameTex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("[main] game exited\n");
    return 0;
}