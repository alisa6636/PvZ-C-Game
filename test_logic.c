/*
 * test_logic.c - 邏輯測試程式（feature/logic 分支）
 * 不需要 SDL2，用一般 C 編譯器即可執行
 * 目的：驗證 game_init / load_level / update_playing 等核心邏輯
 *
 * 編譯（MinGW/GCC）：gcc test_logic.c logic.c -o test_logic.exe
 * 編譯（MSVC）    ：cl test_logic.c logic.c
 */
#include "game.h"
#include <stdio.h>

/* 簡易斷言：通過印 ✓，失敗印 ✗ 並累計失敗數 */
static int failures = 0;
#define CHECK(cond, msg) do { \
    if (cond) { printf("  [PASS] %s\n", msg); } \
    else { printf("  [FAIL] %s\n", msg); failures++; } \
} while (0)

int main(void) {
    Game g;
    game_init(&g);

    printf("=== 植物大戰殭屍 邏輯測試 ===\n\n");
    printf("初始狀態: state=%d, sun=%d, level=%d\n\n",
           g.state, g.sun, g.currentLevel);

    /* 載入第 1 關 */
    load_level(&g, 1);
    printf("載入關卡 1: %s\n", g.levels[0].name);
    printf("殭屍預算=%d, 生成間隔=%d 幀, Boss血量=%d\n\n",
           g.levels[0].zombieBudget, g.levels[0].spawnInterval,
           g.levels[0].bossHp);

    /* 種一些植物測試（先給充足陽光以便測試戰鬥） */
    g.sun = 500;
    place_plant(&g, PLANT_SUNFLOWER, 0, 0);
    place_plant(&g, PLANT_PEA_SHOOTER, 1, 0);
    place_plant(&g, PLANT_WALL_NUT, 2, 0);
    printf("種植後: sun=%d (500 - 50向日葵 - 100豌豆 - 50堅果 = 300)\n", g.sun);
    printf("  → 實際 sun=%d %s\n\n", g.sun, (g.sun == 300 ? "✓" : "✗"));

    /* 模擬執行 2000 幀（約 33 秒） */
    printf("開始模擬 2000 幀...\n");
    for (int frame = 0; frame < 2000; frame++) {
        update_playing(&g);
        if (g.state != STATE_PLAYING) {
            printf("  第 %d 幀: 狀態改變 → state=%d\n", frame, g.state);
            break;
        }
    }

    /* 統計結果 */
    int activeZ = 0, activeP = 0, activePr = 0, activeS = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)     if (g.zombies[i].active) activeZ++;
    for (int i = 0; i < MAX_PLANTS; i++)      if (g.plants[i].active) activeP++;
    for (int i = 0; i < MAX_PROJECTILES; i++) if (g.projectiles[i].active) activePr++;
    for (int i = 0; i < MAX_SUN; i++)         if (g.suns[i].active) activeS++;

    printf("\n=== 2000 幀後統計 ===\n");
    printf("存活殭屍: %d\n", activeZ);
    printf("存活植物: %d\n", activeP);
    printf("飛行豌豆: %d\n", activePr);
    printf("場上陽光: %d\n", activeS);
    printf("擊殺數:   %d\n", g.zombiesKilled);
    printf("目前陽光: %d\n", g.sun);
    printf("遊戲狀態: %d (0=選單,2=遊戲中,4=過關,5=失敗)\n", g.state);

    /* 測試關卡推進 next_level */
    printf("\n=== 關卡推進測試 ===\n");
    int before = g.currentLevel;
    bool ok = next_level(&g);
    printf("next_level(): 回傳=%s, 關卡 %d → %d\n",
           ok ? "true" : "false", before, g.currentLevel);
    printf("新關卡: %s\n", g.levels[g.currentLevel - 1].name);
    printf("新關卡陽光=%d, 擊殺數=%d, 狀態=%d\n", g.sun, g.zombiesKilled, g.state);

    /* 測試櫻桃炸彈爆炸 */
    printf("\n=== 櫻桃炸彈測試 ===\n");
    g.sun = 500;
    /* 在 (3,2) 種櫻桃炸彈 */
    place_plant(&g, PLANT_CHERRY_BOMB, 3, 2);
    /* 在炸彈旁生成一隻普通殭屍（同列、爆炸範圍內但不啃到炸彈） */
    spawn_zombie(&g, ZOMBIE_NORMAL, 3);
    g.zombies[0].x = 3 * CELL_W + 20;   /* 第 3 欄：在 3x3 爆炸範圍內，但不在炸彈格子(第2欄) */
    int zBefore = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) zBefore++;
    printf("爆炸前: 存活殭屍=%d\n", zBefore);
    /* 跑 70 幀（引信 60 幀 + 緩衝） */
    for (int f = 0; f < 70; f++) update_playing(&g);
    int zAfter = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) zAfter++;
    printf("爆炸後: 存活殭屍=%d, 擊殺數=%d\n", zAfter, g.zombiesKilled);
    printf("  → 櫻桃炸彈 3x3 範圍傷害 1800，普通殭屍(200hp)應被秒殺 %s\n",
           (zAfter < zBefore ? "✓" : "✗"));

    /* ===== 邊界測試 ===== */
    printf("\n=== 邊界測試 ===\n");

    /* 1. 陽光不足時种植應該失敗（place_plant 是 void，改檢查結果） */
    load_level(&g, 1);
    g.sun = 0;
    place_plant(&g, PLANT_SUNFLOWER, 0, 0);
    bool planted = false;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].row == 0 && g.plants[i].col == 0)
            planted = true;
    CHECK(!planted, "陽光不足(0)時种植失敗");
    CHECK(g.sun == 0, "种植失敗後陽光不變");

    /* 2. 無效列的殭屍應該被忽略（不 crash、不建立） */
    int zCountBefore = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) zCountBefore++;
    spawn_zombie(&g, ZOMBIE_NORMAL, -1);
    spawn_zombie(&g, ZOMBIE_NORMAL, ROWS);
    int zCountAfter = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) zCountAfter++;
    CHECK(zCountAfter == zCountBefore, "無效列(-1, ROWS)的殭屍被忽略");

    /* 3. 殭屍走到最左邊 → 遊戲失敗（速度 0.2/幀，直接設在界外讓它立刻觸發） */
    load_level(&g, 1);
    spawn_zombie(&g, ZOMBIE_NORMAL, 0);
    g.zombies[0].x = -25;   /* 已小於 -20，下一幀移動後即判定失敗 */
    for (int f = 0; f < 10 && g.state == STATE_PLAYING; f++) update_playing(&g);
    CHECK(g.state == STATE_GAME_OVER, "殭屍突破左邊界 → 遊戲失敗");

    /* 4. 暫停/繼續 */
    load_level(&g, 1);
    g.state = STATE_PLAYING;
    toggle_pause(&g);
    CHECK(g.state == STATE_PAUSED, "toggle_pause: PLAYING → PAUSED");
    /* 暫停中 update_playing 不應該改變遊戲內容 */
    int sunBeforePause = g.sun;
    for (int f = 0; f < 100; f++) update_playing(&g);
    CHECK(g.state == STATE_PAUSED, "暫停中狀態維持 PAUSED");
    CHECK(g.sun == sunBeforePause, "暫停中陽光不會增加");
    toggle_pause(&g);
    CHECK(g.state == STATE_PLAYING, "toggle_pause: PAUSED → PLAYING");

    printf("\n=== 測試完成 ===\n");
    printf("失敗項目: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
