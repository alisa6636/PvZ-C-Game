/*
 * test_logic.c - 邏輯測試程式（feature/logic 分支）
 * 不需要 SDL2，用一般 C 編譯器即可執行
 * 目的：驗證 game_init / load_level / update_playing 等核心邏輯
 *       （整合後：game_init 等來自 objects.c，劇情接線來自 story.c）
 *
 * 編譯（MinGW/GCC）：gcc test_logic.c logic.c objects.c story.c -o test_logic.exe
 * 編譯（MSVC）    ：cl /utf-8 /W3 test_logic.c logic.c objects.c story.c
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
    printf("  → 櫻桃炸彈 3x3 範圍傷害 400，普通殭屍(200hp)應被秒殺 %s\n",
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

    /* 1b. 殭屍站在格子上時不能种植，且不扣陽光 */
    load_level(&g, 1);
    g.sun = 500;
    spawn_zombie(&g, ZOMBIE_NORMAL, 0);
    g.zombies[0].x = 2 * CELL_W + 10;   /* 腳趾(170+40=210)踩在第 0 列、第 2 欄 */
    place_plant(&g, PLANT_SUNFLOWER, 0, 2);
    bool plantedOnZombie = false;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].row == 0 && g.plants[i].col == 2)
            plantedOnZombie = true;
    CHECK(!plantedOnZombie, "殭屍站著的格子不能种植");
    CHECK(g.sun == 500, "殭屍格子种植失敗後陽光不變");
    /* 對照組：同一列沒有殭屍的格子（第 5 欄）可以正常种 */
    place_plant(&g, PLANT_SUNFLOWER, 0, 5);
    bool plantedNextToZombie = false;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].row == 0 && g.plants[i].col == 5)
            plantedNextToZombie = true;
    CHECK(plantedNextToZombie, "殭屍旁邊的格子仍可正常种植");
    CHECK(g.sun == 450, "正常种植後正確扣 50 陽光");

    /* 1c. 腳趾判定：z->x 在第 0 欄尾端，但腳趾已踩進第 1 欄
     *     （舊判定用 z->x 會誤擋第 0 欄；新判定用腳趾才符合畫面） */
    load_level(&g, 1);
    g.sun = 500;
    spawn_zombie(&g, ZOMBIE_NORMAL, 0);
    g.zombies[0].x = CELL_W - 1;   /* x=79：腳趾(79+40=119)在第 1 欄 */
    place_plant(&g, PLANT_SUNFLOWER, 0, 0);
    bool footCol0 = false;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].row == 0 && g.plants[i].col == 0)
            footCol0 = true;
    CHECK(footCol0, "腳趾不在第 0 欄時，第 0 欄可以种植（舊判定會誤擋）");
    CHECK(g.sun == 450, "第 0 欄种植成功扣 50 陽光");
    place_plant(&g, PLANT_SUNFLOWER, 0, 1);
    bool footCol1 = false;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].row == 0 && g.plants[i].col == 1)
            footCol1 = true;
    CHECK(!footCol1, "腳趾踩進第 1 欄時，第 1 欄不能种植");
    CHECK(g.sun == 450, "第 1 欄种植失敗後陽光不變");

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

    /* 5. 關卡選擇 select_level */
    load_level(&g, 1);
    CHECK(select_level(&g, 3), "select_level(3) 成功");
    CHECK(g.currentLevel == 3, "選擇後 currentLevel=3");
    CHECK(g.state == STATE_PLAYING, "選擇後進入遊戲中");
    int lvBefore = g.currentLevel;
    CHECK(!select_level(&g, 0), "select_level(0) 被拒絕");
    CHECK(!select_level(&g, MAX_LEVELS + 1), "select_level(6) 被拒絕");
    CHECK(g.currentLevel == lvBefore, "無效選擇不改變目前關卡");

    /* 6. 多隻殭屍啃食同一棵植物 */
    load_level(&g, 1);
    g.sun = 500;
    place_plant(&g, PLANT_WALL_NUT, 0, 4);   /* 第 0 列、第 4 欄種堅果 */
    Plant *nut = NULL;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].type == PLANT_WALL_NUT)
            nut = &g.plants[i];
    CHECK(nut != NULL && nut->hp == 2000, "堅果種植成功（HP=2000）");

    /* 生成 3 隻一般殭屍，全部放在堅果格子內（每幀各扣 1 血） */
    for (int k = 0; k < 3; k++) spawn_zombie(&g, ZOMBIE_NORMAL, 0);
    Zombie *zs[3];
    int found = 0;
    for (int i = 0; i < MAX_ZOMBIES && found < 3; i++)
        if (g.zombies[i].active) zs[found++] = &g.zombies[i];
    CHECK(found == 3, "3 隻殭屍生成成功");
    for (int k = 0; k < 3; k++) zs[k]->x = 4 * CELL_W + 20;  /* 腳趾(340+40=380)落在堅果格子內 */

    update_playing(&g);   /* 跑 1 幀 */
    CHECK(nut->hp == 1997, "3 隻一起啃：HP 2000→1997（各扣 1）");
    CHECK(zs[0]->eating && zs[1]->eating && zs[2]->eating,
          "3 隻殭屍都處於啃食狀態");

    /* 再跑 700 幀：2000/3 ≈ 667 幀後堅果應被啃完 */
    for (int f = 0; f < 700; f++) update_playing(&g);
    CHECK(!nut->active, "堅果被 3 隻殭屍啃完");

    /* 7. plant_cost 造價查詢 */
    CHECK(plant_cost(PLANT_SUNFLOWER) == 50,  "plant_cost: 向日葵=50");
    CHECK(plant_cost(PLANT_PEA_SHOOTER) == 100, "plant_cost: 豌豆射手=100");
    CHECK(plant_cost(PLANT_WALL_NUT) == 50,   "plant_cost: 堅果=50");
    CHECK(plant_cost(PLANT_CHERRY_BOMB) == 200, "plant_cost: 櫻桃炸彈=200");
    CHECK(plant_cost(PLANT_NONE) == -1,       "plant_cost: 無效植物回傳 -1");

    /* 8. 波次生成數量由 frameCount 推算（第 1 關：間隔隨進度縮短） */
    load_level(&g, 1);
    for (int f = 0; f < 900; f++) update_playing(&g);
    int waveCount = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) waveCount++;
    CHECK(waveCount == 2, "900 幀後恰好生成 2 隻（第 360/690 幀各一隻）");

    /* 8b. 越打越快驗證：第 1350 幀已生成 4 隻
     *     （舊固定間隔 360 幀在此幀只有 3 隻；加速後第 4 隻提前到 1260 幀） */
    load_level(&g, 1);
    for (int f = 0; f < 1350; f++) update_playing(&g);
    waveCount = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) waveCount++;
    CHECK(waveCount == 4, "1350 幀已生成 4 隻（證明生成間隔越打越短）");

    /* 9. 第 1 關：前幾波一般殭屍、最後才來旗幟（enemies[] = { 一般, 旗幟 }，遞進選敵） */
    load_level(&g, 1);
    for (int f = 0; f < 400; f++) update_playing(&g);   /* 只生成第 1 隻（360 幀） */
    bool firstIsNormal = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_NORMAL) firstIsNormal = true;
    CHECK(firstIsNormal, "第 1 關：前段生成的是一般殭屍（非旗幟）");

    load_level(&g, 1);
    for (int f = 0; f < 1500; f++) update_playing(&g);
    bool hasFlag = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_FLAG) hasFlag = true;
    CHECK(hasFlag, "第 1 關：後段出現旗幟殭屍");

    load_level(&g, 2);
    for (int f = 0; f < 1750; f++) update_playing(&g);
    bool hasBucket = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_BUCKET) hasBucket = true;
    CHECK(hasBucket, "第 2 關：出現鐵桶殭屍");

    /* 10. 第 3 關引入旗幟殭屍（enemies[] 含 ZOMBIE_FLAG） */
    load_level(&g, 3);
    for (int f = 0; f < 3200; f++) update_playing(&g);
    hasFlag = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_FLAG) hasFlag = true;
    CHECK(hasFlag, "第 3 關：出現旗幟殭屍");

    /* 10b. 第 4 關引入錐形殭屍（enemies[] 含 ZOMBIE_CONE） */
    load_level(&g, 4);
    for (int f = 0; f < 3000; f++) update_playing(&g);
    bool hasCone = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_CONE) hasCone = true;
    CHECK(hasCone, "第 4 關：出現錐形殭屍");

    /* 10c. 第 5 關引入鐵桶殭屍（enemies[] 含 ZOMBIE_BUCKET） */
    load_level(&g, 5);
    for (int f = 0; f < 2900; f++) update_playing(&g);
    hasBucket = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == ZOMBIE_BUCKET) hasBucket = true;
    CHECK(hasBucket, "第 5 關：出現鐵桶殭屍");

    /* 11. Boss 生成與過關判定 */
    load_level(&g, 1);
    for (int f = 0; f < 2160; f++) update_playing(&g);   /* 6 隻全生成（每 360 幀一隻） */
    int alive = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) if (g.zombies[i].active) alive++;
    CHECK(alive == 6, "2160 幀後 6 隻殭屍全部生成");

    /* 手動擊殺全部 6 隻（模擬玩家全滅）→ 應生成 Boss
     * （整合後：第一幀先走 Boss 出場演出鉤子；此測試沒啟動劇情，
     *  story_boss_enter 不做任何事，第二幀才真正生成 Boss） */
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active) { g.zombies[i].active = false; g.zombiesKilled++; }
    update_playing(&g);
    update_playing(&g);
    int bossCount = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == g.levels[0].bossType) bossCount++;
    CHECK(bossCount == 1, "波次清空後 Boss 生成");

    /* Boss 出場應同時派出 3 隻護衛（共 4 隻：1 Boss + 3 護衛一般殭屍） */
    int totalAfterBoss = 0, escortNormal = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        if (!g.zombies[i].active) continue;
        totalAfterBoss++;
        if (g.zombies[i].type == ZOMBIE_NORMAL) escortNormal++;
    }
    CHECK(totalAfterBoss == 4, "Boss 出場同時派出 3 隻護衛（場上共 4 隻）");
    CHECK(escortNormal == 3, "3 隻護衛都是一般殭屍");

    /* 擊殺 Boss → 應判定過關 */
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active) { g.zombies[i].active = false; g.zombiesKilled++; }
    update_playing(&g);
    CHECK(g.state == STATE_LEVEL_CLEAR, "擊殺 Boss 後判定過關");

    /* 12. Boss 出場演出整合測試（story.c 接線驗證） */
    printf("\n=== Boss 出場演出整合測試 ===\n");
    load_level(&g, 1);
    show_story(&g, 1);
    CHECK(g.state == STATE_STORY, "show_story: 狀態切到 STORY");
    CHECK(g.levels[0].name[0] != '\0', "show_story: 關卡名稱由劇情分支填入");
    while (story_next(&g)) { }
    CHECK(g.state == STATE_PLAYING, "開場劇情播完回到 PLAYING");

    /* 跑到波次預算用完（6 隻 × 360 幀），再清空場上 */
    for (int f = 0; f < 2400 && g.state == STATE_PLAYING; f++) update_playing(&g);
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active) { g.zombies[i].active = false; g.zombiesKilled++; }
    update_playing(&g);   /* 這一幀應觸發 Boss 出場演出 */
    CHECK(g.state == STATE_STORY, "Boss 生成幀觸發出場演出（狀態=STORY）");
    CHECK(story_is_boss_phase(), "演出階段為 Boss 出場");
    CHECK(story_speaker() != NULL && story_text() != NULL, "Boss 台詞有說話者與內容");
    while (story_next(&g)) { }
    CHECK(g.state == STATE_PLAYING, "Boss 台詞播完回到 PLAYING");
    update_playing(&g);   /* 這一幀才真正生成 Boss */
    int boss2 = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g.zombies[i].active && g.zombies[i].type == g.levels[0].bossType) boss2++;
    CHECK(boss2 == 1, "演出結束後 Boss 才真正生成");

    /* 13. 櫻桃炸彈調弱驗證：400 傷害 → 鐵桶(200血+300防具)炸後防具全破、本體剩 100 血存活 */
    load_level(&g, 1);
    g.sun = 500;
    place_plant(&g, PLANT_CHERRY_BOMB, 2, 3);
    spawn_zombie(&g, ZOMBIE_BUCKET, 2);
    g.zombies[0].x = 3 * CELL_W + 40;   /* 腳趾(280+40=320)在第 4 欄＝櫻桃右側十字格 */
    for (int f = 0; f < 70; f++) update_playing(&g);
    CHECK(g.zombies[0].active, "櫻桃炸不死的鐵桶殭屍（400 傷害 < 500 總血）");
    CHECK(g.zombies[0].hp == 100, "鐵桶殭屍炸後剩 100 血（防具 300 全破＋溢出 100 扣本體）");
    CHECK(g.zombies[0].armorHp == 0, "鐵桶防具被炸毀（armorHp=0）");

    /* 13b. 櫻桃 3x3 九宮格：對角格的殭屍也會被炸到（十字範圍則不会） */
    load_level(&g, 1);
    g.sun = 500;
    place_plant(&g, PLANT_CHERRY_BOMB, 2, 3);   /* 櫻桃在 row=2, col=3 */
    spawn_zombie(&g, ZOMBIE_NORMAL, 3);          /* 殭屍在 row=3（櫻桃下一列） */
    g.zombies[0].x = 4 * CELL_W;                 /* 腳趾(320+40=360)在第 4 欄＝櫻桃右下對角格 */
    for (int f = 0; f < 70; f++) update_playing(&g);
    CHECK(!g.zombies[0].active, "櫻桃 3x3：對角格（右下）的普通殭屍也被炸死");

    /* 14. 殭屍站在櫻桃格上：不能吃掉櫻桃，櫻桃照常爆炸並炸死殭屍 */
    load_level(&g, 1);
    g.sun = 500;
    place_plant(&g, PLANT_CHERRY_BOMB, 2, 3);
    spawn_zombie(&g, ZOMBIE_NORMAL, 2);
    g.zombies[0].x = 3 * CELL_W;   /* 腳趾(240+40=280)踩在櫻桃格內 */
    for (int f = 0; f < 70; f++) update_playing(&g);
    bool cherryGone = true;
    for (int i = 0; i < MAX_PLANTS; i++)
        if (g.plants[i].active && g.plants[i].type == PLANT_CHERRY_BOMB) cherryGone = false;
    CHECK(cherryGone, "殭屍站在櫻桃格上，櫻桃仍會爆炸（不會被吃掉）");
    CHECK(!g.zombies[0].active, "爆炸炸死同格的普通殭屍");

    /* 15. 擊殺獎勵已移除：任何關卡擊殺殭屍都不給陽光（回歸測試） */
    /* 15a. 第 1 關：擊殺不給陽光（維持原版） */
    load_level(&g, 1);
    g.sun = 1000;
    place_plant(&g, PLANT_CHERRY_BOMB, 2, 3);   /* 扣 200 → 800 */
    spawn_zombie(&g, ZOMBIE_NORMAL, 2);
    g.zombies[0].x = 4 * CELL_W;                 /* 腳趾在第 4 欄＝櫻桃右側十字格 */
    for (int f = 0; f < 70; f++) update_playing(&g);
    CHECK(!g.zombies[0].active, "第 1 關：櫻桃炸死普通殭屍");
    CHECK(g.sun == 800, "第 1 關：擊殺不給陽光（sun 維持 800）");

    /* 15b. 第 4 關：擊殺也不給陽光（擊殺獎勵功能已移除） */
    load_level(&g, 4);
    g.sun = 1000;
    place_plant(&g, PLANT_CHERRY_BOMB, 2, 3);   /* 扣 200 → 800 */
    spawn_zombie(&g, ZOMBIE_NORMAL, 2);
    g.zombies[0].x = 4 * CELL_W;
    for (int f = 0; f < 70; f++) update_playing(&g);
    CHECK(!g.zombies[0].active, "第 4 關：櫻桃炸死普通殭屍");
    CHECK(g.sun == 800, "第 4 關：擊殺不給陽光（sun 維持 800）");

    /* 16. 回歸測試：棋盤全部 45 格（9 欄 × 5 列）都能種
     *     舊 bug：MAX_PLANTS=30 < 45，種滿 30 株後右邊三欄無聲失敗 */
    load_level(&g, 1);
    g.sun = 99999;
    int plantedCount = 0;
    for (int col = 0; col < COLS; col++) {
        for (int row = 0; row < ROWS; row++) {
            int before = g.sun;
            place_plant(&g, PLANT_SUNFLOWER, row, col);
            if (g.sun != before) plantedCount++;
        }
    }
    CHECK(plantedCount == ROWS * COLS, "棋盤全部 45 格都能種（右三欄不再被擋）");

    /* 17. 鏟子挖除植物：釋放槽位、陽光不退（原版規則） */
    load_level(&g, 1);
    g.sun = 500;
    place_plant(&g, PLANT_SUNFLOWER, 2, 4);   /* 500 - 50 = 450 */
    CHECK(g.sun == 450, "種向日葵後 sun=450");
    CHECK(remove_plant(&g, 2, 4), "remove_plant 挖到植物回傳 true");
    CHECK(g.sun == 450, "挖除後不退陽光（原版規則）");
    place_plant(&g, PLANT_WALL_NUT, 2, 4);    /* 槽位已釋放，可補種 */
    CHECK(g.sun == 400, "挖除後同格可補種（450 - 50 = 400）");
    CHECK(!remove_plant(&g, 3, 3), "挖空格回傳 false");

    /* 18. 完整流程模擬：5 關從頭打到尾（模擬真實遊戲狀態機）
     *     流程：選單開始 → 開場劇情 → 波次戰鬥（秒殺模擬）→
     *           Boss 出場劇情 → Boss+護衛生成 → 擊殺 → 過關 → 下一關……
     *     目的：驗證「Boss 劇情狀態機」與「關卡推進」在真實流程中不會互相干擾，
     *           每一關都真的打得死 Boss、過得了關。 */
    printf("\n=== 完整流程模擬：5 關從頭打到尾 ===\n");
    game_init(&g);
    load_level(&g, 1);
    show_story(&g, 1);
    while (story_next(&g)) { }   /* 點完第 1 關開場對話 */
    CHECK(g.state == STATE_PLAYING, "模擬：開場劇情播完進入 PLAYING");

    for (int level = 1; level <= MAX_LEVELS; level++) {
        bool bossStorySeen = false;
        bool bossSpawned   = false;
        int  guard = 0;

        while (guard < 30000) {
            if (g.state == STATE_PLAYING) {
                /* 模擬玩家：把場上所有殭屍秒殺（含 Boss 護衛）。
                 * 在 update_playing 之前擊殺 → 殭屍不會移動就不會闖入房子 */
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (g.zombies[i].active) {
                        g.zombies[i].active = false;
                        g.zombiesKilled++;
                    }
                }
                update_playing(&g);
            } else if (g.state == STATE_STORY && story_is_boss_phase()) {
                /* Boss 出場劇情：點完台詞後，下一幀才真正生成 Boss */
                bossStorySeen = true;
                while (story_next(&g)) { }
                update_playing(&g);   /* 這一幀生成 Boss + 3 護衛 */
                int bossCount = 0, total = 0;
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (!g.zombies[i].active) continue;
                    total++;
                    if (g.zombies[i].type == g.levels[level - 1].bossType) bossCount++;
                }
                if (bossCount == 1 && total == 4) {
                    bossSpawned = true;
                    /* Boss 血量與 isBoss 標記：應等於關卡表的 bossHp。
                     * 回歸測試：原本第 1~4 關的 Boss 種類與一般殭屍相同，
                     * bossHp 沒有被套用，Boss 只有 200 滴血、跟一般殭屍沒兩樣 */
                    for (int i = 0; i < MAX_ZOMBIES; i++) {
                        if (g.zombies[i].active &&
                            g.zombies[i].type == g.levels[level - 1].bossType) {
                            char hpMsg[128];
                            snprintf(hpMsg, sizeof(hpMsg),
                                     "第 %d 關：Boss 有 isBoss 標記", level);
                            CHECK(g.zombies[i].isBoss, hpMsg);
                            snprintf(hpMsg, sizeof(hpMsg),
                                     "第 %d 關：Boss 血量 = 關卡表 bossHp（%d）",
                                     level, g.levels[level - 1].bossHp);
                            CHECK(g.zombies[i].maxHp == g.levels[level - 1].bossHp, hpMsg);
                            break;
                        }
                    }
                }
            } else {
                break;   /* LEVEL_CLEAR / GAME_OVER / GAME_CLEAR：本關結束 */
            }
            guard++;
        }

        char msg[128];
        snprintf(msg, sizeof(msg), "第 %d 關：Boss 出場劇情有播放", level);
        CHECK(bossStorySeen, msg);
        snprintf(msg, sizeof(msg), "第 %d 關：Boss + 3 護衛有生成（共 4 隻）", level);
        CHECK(bossSpawned, msg);
        snprintf(msg, sizeof(msg), "第 %d 關：擊殺後判定過關（LEVEL_CLEAR）", level);
        CHECK(g.state == STATE_LEVEL_CLEAR, msg);

        if (level < MAX_LEVELS) {
            bool advanced = next_level(&g);
            snprintf(msg, sizeof(msg), "第 %d 關：next_level 進入第 %d 關", level, level + 1);
            CHECK(advanced && g.currentLevel == level + 1, msg);
            show_story(&g, level + 1);
            while (story_next(&g)) { }   /* 點完下一關開場對話 */
            snprintf(msg, sizeof(msg), "第 %d 關：下一關開場劇情播完回到 PLAYING", level + 1);
            CHECK(g.state == STATE_PLAYING, msg);
        } else {
            bool advanced = next_level(&g);
            CHECK(!advanced && g.state == STATE_GAME_CLEAR,
                  "第 5 關：破關後 next_level → GAME_CLEAR（全破）");
        }
    }

    printf("\n=== 測試完成 ===\n");
    printf("失敗項目: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
