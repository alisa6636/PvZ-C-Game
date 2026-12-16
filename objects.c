/*
 * objects.c - 植物大戰殭屍 (C + SDL2)
 * 物件定義：植物/殭屍資料表、5 關關卡設定、初始化與查詢函式
 * 分支：feature/objects
 *
 * 本檔為純 C（不依賴 SDL2），可獨立編譯：
 *   cl /utf-8 /W3 /c objects.c        （MSVC）
 *   gcc -std=c99 -Wall -c objects.c   （MinGW/GCC）
 */
#include "game.h"

#include <string.h>   /* memset */
#include <stdlib.h>   /* srand */
#include <time.h>     /* time */

/* ===== 植物資料表 =====
 * 每种植物的預設屬性（血量、行動冷卻、陽光造價）。
 * 冷卻單位：影格（FPS=60），60 影格 = 1 秒。
 * 索引 = PlantType；logic 分支種植物時以此為基準。 */
static const Plant plantTable[PLANT_COUNT] = {
    [PLANT_NONE] = { 0 },

    /* 向日葵：300 血、每 600 幀（10 秒）生產一次陽光、造價 50 */
    [PLANT_SUNFLOWER] = {
        .type = PLANT_SUNFLOWER,
        .hp = 300, .maxHp = 300,
        .cooldown = 600,
        .cost = 50,
    },

    /* 豌豆射手：300 血、每 90 幀（1.5 秒）發射豌豆、造價 100 */
    [PLANT_PEA_SHOOTER] = {
        .type = PLANT_PEA_SHOOTER,
        .hp = 300, .maxHp = 300,
        .cooldown = 90,
        .cost = 100,
    },

    /* 堅果：2000 血、無攻擊（純阻擋）、造價 50（原 1000 血，調硬讓它更耐啃） */
    [PLANT_WALL_NUT] = {
        .type = PLANT_WALL_NUT,
        .hp = 2000, .maxHp = 2000,
        .cooldown = 0,
        .cost = 50,
    },

    /* 櫻桃炸彈：放下後 60 幀（1 秒）引信引爆、範圍爆炸後消失、造價 200
     * （原 150 太便宜、範圍傷害又高，調升造價；殭屍無法啃食炸彈） */
    [PLANT_CHERRY_BOMB] = {
        .type = PLANT_CHERRY_BOMB,
        .hp = 1, .maxHp = 1,
        .cooldown = 60,
        .cost = 200,
    },
};

/* ===== 殭屍資料表 =====
 * 每種殭屍的預設屬性（血量、防具、速度、啃食傷害）。
 * 速度單位：像素/影格；棋盤寬 COLS*CELL_W = 720 像素。
 * 索引 = ZombieType；logic 分支生成殭屍時以此為基準。 */
static const Zombie zombieTable[ZOMBIE_COUNT] = {
    [ZOMBIE_NONE] = { 0 },

    /* 一般殭屍：200 血、慢速 */
    [ZOMBIE_NORMAL] = {
        .type = ZOMBIE_NORMAL,
        .hp = 200, .maxHp = 200,
        .armorHp = 0,
        .speed = 0.2f,
        .damage = 1,
    },

    /* 旗幟殭屍：200 血、速度快（催進群） */
    [ZOMBIE_FLAG] = {
        .type = ZOMBIE_FLAG,
        .hp = 200, .maxHp = 200,
        .armorHp = 0,
        .speed = 0.4f,
        .damage = 1,
    },

    /* Cone 頭殭屍：200 血 + 160 防具（Cone 頭吸收；原 370 太硬，調弱） */
    [ZOMBIE_CONE] = {
        .type = ZOMBIE_CONE,
        .hp = 200, .maxHp = 200,
        .armorHp = 160,
        .speed = 0.2f,
        .damage = 1,
    },

    /* 鐵桶殭屍：200 血 + 300 防具（鐵桶吸收；原 1100→500→300，逐步調弱） */
    [ZOMBIE_BUCKET] = {
        .type = ZOMBIE_BUCKET,
        .hp = 200, .maxHp = 200,
        .armorHp = 300,
        .speed = 0.2f,
        .damage = 1,
    },

    /* Boss：血量由關卡定義（Level.bossHp）決定，生成時覆寫，
     * 故模板 hp 預設 0；速度慢、啃食傷害高 */
    [ZOMBIE_BOSS] = {
        .type = ZOMBIE_BOSS,
        .hp = 0, .maxHp = 0,
        .armorHp = 0,
        .speed = 0.1f,
        .damage = 2,
    },
};

/* ===== 關卡設定（5 關） =====
 * 關卡名稱為英文占位，正式劇情名稱之後由 story 分支填入。
 * zombieBudget：本關殭屍總數；spawnInterval：生成間隔（影格）。
 * unlockable：本關可使用的植物（目前 4 種全部關卡開放；之後新增植物再擴充）。
 * enemies/enemyCount：本關出現的敵人種類（由弱到強排列，生成時「依進度遞進」：
 *   前期出前面的弱敵人、後期才遞進到後面的強敵人）：
 *     L1 一般+旗幟｜L2 一般+鐵桶｜L3 一般+旗幟+Cone｜L4 +鐵桶｜L5 全部。
 * bossType：本關 Boss 種類（對應 story 的 Boss：
 *   旗幟殭屍頭目／鐵桶王／錐頭巨無霸／旗幟大隊長／殭屍王）。 */
static const Level levelTable[MAX_LEVELS] = {
    /* 第 1 關「夜色警報」：前幾波一般殭屍、最後才來旗幟（Boss=旗幟殭屍頭目），2 種 */
    {
        .levelId = 1, .name = "Level 1 - Front Lawn",
        .zombieBudget = 6, .spawnInterval = 360,
        .enemies = { ZOMBIE_NORMAL, ZOMBIE_FLAG },
        .enemyCount = 2,
        .bossType = ZOMBIE_FLAG, .bossHp = 400,
        .unlockable = { PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB },
    },
    /* 第 2 關「溫室停電」：一般+鐵桶（Boss=鐵桶王），2 種 */
    {
        .levelId = 2, .name = "Level 2 - Night Fog",
        .zombieBudget = 9, .spawnInterval = 300,
        .enemies = { ZOMBIE_NORMAL, ZOMBIE_BUCKET },
        .enemyCount = 2,
        .bossType = ZOMBIE_BUCKET, .bossHp = 600,
        .unlockable = { PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB },
    },
    /* 第 3 關「積水步道」：一般+旗幟+Cone（Boss=錐頭巨無霸），3 種 */
    {
        .levelId = 3, .name = "Level 3 - Pool Side",
        .zombieBudget = 12, .spawnInterval = 260,
        .enemies = { ZOMBIE_NORMAL, ZOMBIE_FLAG, ZOMBIE_CONE },
        .enemyCount = 3,
        .bossType = ZOMBIE_CONE, .bossHp = 800,
        .unlockable = { PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB },
    },
    /* 第 4 關「屋頂斷訊」：一般+旗幟+Cone+鐵桶（Boss=旗幟大隊長），4 種 */
    {
        .levelId = 4, .name = "Level 4 - Roof Top",
        .zombieBudget = 15, .spawnInterval = 220,
        .enemies = { ZOMBIE_NORMAL, ZOMBIE_FLAG, ZOMBIE_CONE, ZOMBIE_BUCKET },
        .enemyCount = 4,
        .bossType = ZOMBIE_FLAG, .bossHp = 1000,
        .unlockable = { PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB },
    },
    /* 第 5 關「黎明前線」：全部種類（Boss=殭屍王），5 種 */
    {
        .levelId = 5, .name = "Level 5 - Final Showdown",
        .zombieBudget = 18, .spawnInterval = 180,
        .enemies = { ZOMBIE_NORMAL, ZOMBIE_FLAG, ZOMBIE_CONE, ZOMBIE_BUCKET, ZOMBIE_BOSS },
        .enemyCount = 5,
        .bossType = ZOMBIE_BOSS, .bossHp = 1500,
        .unlockable = { PLANT_SUNFLOWER, PLANT_PEA_SHOOTER, PLANT_WALL_NUT, PLANT_CHERRY_BOMB },
    },
};

/* ===== 初始化 ===== */

/* 初始化整個遊戲狀態：
 * - 全部物件歸零（視為未使用）
 * - 狀態回到主選單、目前關卡 1、初始陽光 150
 * - 從 levelTable 載入 5 關定義
 * - 設定隨機種子（讓每輪遊戲的殭屍列、陽光位置不同） */
void game_init(Game *g) {
    if (g == NULL) return;

    memset(g, 0, sizeof(Game));

    g->state = STATE_MENU;
    g->currentLevel = 1;
    g->sun = 150;               /* 初始陽光（改回 150，起步較寬裕） */
    g->selectedPlant = PLANT_NONE;
    g->zombiesKilled = 0;
    g->frameCount = 0;
    g->notice[0] = '\0';
    g->noticeTimer = 0;

    /* 載入 5 關定義 */
    for (int i = 0; i < MAX_LEVELS; i++) {
        g->levels[i] = levelTable[i];
    }

    srand((unsigned int)time(NULL));
}

/* 載入指定關卡（levelId：1~MAX_LEVELS）：
 * - 驗證關卡編號，無效直接忽略
 * - 清空棋盤上所有植物/殭屍/投射物/陽光
 * - 重設計數（陽光 150、擊殺 0、影格 0）並進入遊戲狀態
 * 關卡定義正常由 game_init 載入；若尚未載入，這裡會補上。 */
void load_level(Game *g, int levelId) {
    if (g == NULL) return;
    if (levelId < 1 || levelId > MAX_LEVELS) return;

    /* 確保關卡定義已載入 */
    if (g->levels[levelId - 1].levelId != levelId) {
        g->levels[levelId - 1] = levelTable[levelId - 1];
    }

    /* 清空所有物件 */
    for (int i = 0; i < MAX_PLANTS; i++)      g->plants[i].active = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)     g->zombies[i].active = false;
    for (int i = 0; i < MAX_PROJECTILES; i++) g->projectiles[i].active = false;
    for (int i = 0; i < MAX_SUN; i++)         g->suns[i].active = false;

    g->currentLevel = levelId;
    g->sun = 150;               /* 每關開始給 150 陽光（改回 150） */
    g->zombiesKilled = 0;
    g->frameCount = 0;
    g->notice[0] = '\0';
    g->noticeTimer = 0;
    g->state = STATE_PLAYING;
}

/* ===== 名稱查詢（除錯 / UI 用） ===== */

/* 取得植物英文名稱；無效類型回傳 "None" */
const char *plant_name(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER:   return "Sunflower";
        case PLANT_PEA_SHOOTER: return "Pea Shooter";
        case PLANT_WALL_NUT:    return "Wall-nut";
        case PLANT_CHERRY_BOMB: return "Cherry Bomb";
        default:                return "None";
    }
}

/* 取得殭屍英文名稱；無效類型回傳 "None" */
const char *zombie_name(ZombieType t) {
    switch (t) {
        case ZOMBIE_NORMAL: return "Normal Zombie";
        case ZOMBIE_FLAG:   return "Flag Zombie";
        case ZOMBIE_CONE:   return "Conehead Zombie";
        case ZOMBIE_BUCKET: return "Buckethead Zombie";
        case ZOMBIE_BOSS:   return "BOSS";
        default:            return "None";
    }
}

/* ===== 資料表查詢（供 logic / art-audio 分支取用） ===== */

/* 取得植物模板（血量/冷卻/造價）；無效類型回傳 NULL。
 * 回傳值為唯讀，呼叫端不可修改。 */
const Plant *plant_template(PlantType t) {
    if (t <= PLANT_NONE || t >= PLANT_COUNT) return NULL;
    return &plantTable[t];
}

/* 取得殭屍模板（血量/防具/速度/傷害）；無效類型回傳 NULL。
 * 注意：ZOMBIE_BOSS 的血量由關卡定義（Level.bossHp）決定，
 * 生成 Boss 時必須用關卡數值覆寫模板的 hp。 */
const Zombie *zombie_template(ZombieType t) {
    if (t <= ZOMBIE_NONE || t >= ZOMBIE_COUNT) return NULL;
    return &zombieTable[t];
}
