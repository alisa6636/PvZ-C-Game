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
 * 方便診斷「點不到／種錯位」的問題。正式上線可把 DEBUG_LOG 設 0 關閉。 */
#define DEBUG_LOG 1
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

/* 滑鼠左鍵點到種子包：回傳選中的植物，沒點到回傳 PLANT_NONE */
static PlantType seed_packet_at(int mx, int my) {
    for (int i = 0; i < SEED_COUNT; i++) {
        int x = PANEL_X;
        int y = SEED_TOP + i * SEED_GAP;
        if (mx >= x && mx < x + SEED_W && my >= y && my < y + SEED_H) {
            return seed_order[i];
        }
    }
    return PLANT_NONE;
}

/* 把「視窗實體像素座標」換算回「邏輯座標（WINDOW_W x WINDOW_H）」。
 * 全螢幕時 SDL 會把 920x600 的邏輯畫面等比放大、置中（可能留黑邊），
 * 滑鼠事件給的是實體像素，不換算的話點格子／收陽光會偏移。 */
static void window_to_logical(SDL_Window *win, int winX, int winY,
                              int *outX, int *outY) {
    int winW = 0, winH = 0;
    SDL_GetWindowSize(win, &winW, &winH);
    if (winW <= 0 || winH <= 0) {
        *outX = winX;
        *outY = winY;
        return;
    }
    /* 等比縮放比例：取寬、高中較小者，確保畫面不變形 */
    float scale = (float)winW / (float)WINDOW_W;
    float scaleY = (float)winH / (float)WINDOW_H;
    if (scaleY < scale) {
        scale = scaleY;
    }
    /* 邏輯畫面置中，計算左右／上下置中偏移 */
    float offX = ((float)winW - (float)WINDOW_W * scale) * 0.5f;
    float offY = ((float)winH - (float)WINDOW_H * scale) * 0.5f;
    *outX = (int)((winX - offX) / scale);
    *outY = (int)((winY - offY) / scale);
}

/* 處理 STATE_PLAYING / STATE_PAUSED 下的滑鼠左鍵 */
static void handle_left_click(Game *g, int mx, int my) {
    debug_log("click: state=%d mx=%d my=%d selected=%d sun=%d",
              (int)g->state, mx, my, g->selectedPlant, g->sun);

    /* 1. 先檢查是否點到陽光（收陽光優先）
     * 陽光存的是棋盤本地座標，滑鼠的視窗座標要先減掉棋盤偏移 */
    if (collect_sun_at(g, mx - BOARD_X, my - BOARD_Y)) {
        debug_log("  -> collected sun");
        play_sound("sun");
        return;
    }

    /* 2. 點到種子包 → 選取植物 */
    PlantType picked = seed_packet_at(mx, my);
    if (picked != PLANT_NONE) {
        g->selectedPlant = (int)picked;
        debug_log("  -> selected plant %d", (int)picked);
        play_sound("select");
        return;
    }

    /* 3. 點到棋盤且已選植物 → 種下 */
    if (g->selectedPlant != PLANT_NONE) {
        int col = (mx - BOARD_X) / CELL_W;
        int row = (my - BOARD_Y) / CELL_H;
        debug_log("  -> board click col=%d row=%d", col, row);
        if (col >= 0 && col < COLS && row >= 0 && row < ROWS) {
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

/* 處理滑鼠右鍵：取消目前選取的植物 */
static void handle_right_click(Game *g) {
    g->selectedPlant = PLANT_NONE;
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
static void run_loop(Game *g, SDL_Window *win, SDL_Renderer *ren) {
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
                handle_mouse_button(g, e.button.button, lx, ly);
            }
        }

        /* --- 更新 --- */
        if (g->state == STATE_PLAYING) {
            update_playing(g);
        }

        /* --- 繪製 --- */
        render(g, ren);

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

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ren) {
        fprintf(stderr, "[main] SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    /* 設定「邏輯解析度」：遊戲一律用 WINDOW_W x WINDOW_H 的固定座標繪製，
     * SDL 會自動等比縮放（必要時置中留黑邊）填實際視窗／全螢幕大小。
     * 這樣全螢幕時畫面才不會縮在左上角一小塊，也不會被拉伸變形。 */
    SDL_RenderSetLogicalSize(ren, WINDOW_W, WINDOW_H);

    /* 初始化音效（失敗不影響遊戲，只是無聲音） */
    audio_init();

    /* 初始化渲染（SDL2_ttf 中文字型；失敗則退回點陣字型） */
    render_init();

    /* 初始化遊戲狀態並進入主迴圈 */
    Game g;
    game_init(&g);

    printf("[main] game started, window %dx%d\n", WINDOW_W, WINDOW_H);
    run_loop(&g, win, ren);

    /* 清理 */
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("[main] game exited\n");
    return 0;
}