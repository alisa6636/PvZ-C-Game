/*
 * logic.c - 遊戲邏輯（feature/logic 分支）
 * 純 C 實作，不依賴 SDL2，可獨立編譯測試
 * 負責：主更新迴圈、殭屍移動、碰撞、波次生成、5 關流程
 */
#define _CRT_SECURE_NO_WARNINGS
#include "game.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

/* ===== 內部輔助 ===== */

/* 在棋盤上找空格（回傳是否成功） */
static bool is_cell_empty(Game *g, int row, int col) {
    for (int i = 0; i < MAX_PLANTS; i++) {
        if (g->plants[i].active &&
            g->plants[i].row == row &&
            g->plants[i].col == col) {
            return false;
        }
    }
    return true;
}

/* 找一串 active 的物件索引，沒有回傳 -1 */
static int find_inactive_plant(Game *g) {
    for (int i = 0; i < MAX_PLANTS; i++) {
        if (!g->plants[i].active) return i;
    }
    return -1;
}

static int find_inactive_zombie(Game *g) {
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        if (!g->zombies[i].active) return i;
    }
    return -1;
}

static int find_inactive_projectile(Game *g) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g->projectiles[i].active) return i;
    }
    return -1;
}

static int find_inactive_sun(Game *g) {
    for (int i = 0; i < MAX_SUN; i++) {
        if (!g->suns[i].active) return i;
    }
    return -1;
}

/* 取得殭屍統計資料 */
static int count_active_zombies(Game *g) {
    int n = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g->zombies[i].active) n++;
    return n;
}

/* ===== 物件初始化 ===== */

void game_init(Game *g) {
    memset(g, 0, sizeof(Game));
    g->state = STATE_MENU;
    g->currentLevel = 1;
    g->sun = 50;           /* 初始陽光 */
    g->selectedPlant = PLANT_NONE;
    g->frameCount = 0;
    srand((unsigned int)time(NULL));   /* 隨機種子：讓每輪遊戲的殭屍列、陽光位置不同 */

    /* 五關定義（關卡名稱之後由 story 分支填入） */
    const char *names[MAX_LEVELS] = {
        "Level 1 - Front Lawn",
        "Level 2 - Night Fog",
        "Level 3 - Pool Side",
        "Level 4 - Roof Top",
        "Level 5 - Final Showdown"
    };
    int budgets[MAX_LEVELS]   = { 10, 15, 20, 25, 30 };
    int intervals[MAX_LEVELS] = { 300, 250, 200, 150, 120 };
    int bossHp[MAX_LEVELS]    = { 200, 300, 400, 500, 800 };

    for (int i = 0; i < MAX_LEVELS; i++) {
        g->levels[i].levelId = i + 1;
        strncpy(g->levels[i].name, names[i], sizeof(g->levels[i].name) - 1);
        g->levels[i].zombieBudget = budgets[i];
        g->levels[i].spawnInterval = intervals[i];
        g->levels[i].bossHp = bossHp[i];
        g->levels[i].bossType = ZOMBIE_BOSS;
        /* 每關解鎖植物（預設） */
        g->levels[i].unlockable[0] = PLANT_SUNFLOWER;
        g->levels[i].unlockable[1] = PLANT_PEA_SHOOTER;
        g->levels[i].unlockable[2] = (i >= 1) ? PLANT_WALL_NUT : PLANT_CHERRY_BOMB;
    }
}

void load_level(Game *g, int levelId) {
    if (levelId < 1 || levelId > MAX_LEVELS) return;

    /* 清空所有物件 */
    for (int i = 0; i < MAX_PLANTS; i++)      g->plants[i].active = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)     g->zombies[i].active = false;
    for (int i = 0; i < MAX_PROJECTILES; i++) g->projectiles[i].active = false;
    for (int i = 0; i < MAX_SUN; i++)         g->suns[i].active = false;

    g->currentLevel = levelId;
    g->sun = 50;
    g->zombiesKilled = 0;
    g->frameCount = 0;
    g->state = STATE_PLAYING;
}

const char *plant_name(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER:  return "Sunflower";
        case PLANT_PEA_SHOOTER:return "Pea Shooter";
        case PLANT_WALL_NUT:   return "Wall-nut";
        case PLANT_CHERRY_BOMB:return "Cherry Bomb";
        default:               return "None";
    }
}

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

/* ===== 玩家操作 ===== */

/* 取得植物造價（陽光消耗）；無效植物回傳 -1
 * 集中管理造價，place_plant 與 UI（art-audio 分支）都參考這裡 */
int plant_cost(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER:   return 50;
        case PLANT_PEA_SHOOTER: return 100;
        case PLANT_WALL_NUT:    return 50;
        case PLANT_CHERRY_BOMB: return 150;
        default:                return -1;
    }
}

void place_plant(Game *g, PlantType t, int row, int col) {
    if (g->state != STATE_PLAYING) return;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return;
    if (!is_cell_empty(g, row, col)) return;

    /* 陽光照射消耗檢查（造價統一由 plant_cost 提供） */
    int cost = plant_cost(t);
    if (cost < 0) return;
    if (g->sun < cost) return;

    int idx = find_inactive_plant(g);
    if (idx < 0) return;

    g->sun -= cost;
    Plant *p = &g->plants[idx];
    p->active = true;
    p->type = t;
    p->row = row;
    p->col = col;
    p->cooldown = 0;

    /* 依植物類型設定血量與冷卻 */
    switch (t) {
        case PLANT_SUNFLOWER:
            p->hp = p->maxHp = 300;
            p->cooldown = 600;      /* 每 10 秒產陽光 */
            break;
        case PLANT_PEA_SHOOTER:
            p->hp = p->maxHp = 300;
            p->cooldown = 90;       /* 每 1.5 秒發射 */
            break;
        case PLANT_WALL_NUT:
            p->hp = p->maxHp = 1000;
            break;
        case PLANT_CHERRY_BOMB:
            p->hp = p->maxHp = 1;   /* 爆炸後消失 */
            p->cooldown = 60;       /* 引信：60 幀（1 秒）後爆炸 */
            break;
    }
    p->cost = cost;
}

/* 收集陽光（輸入層呼叫，傳入滑鼠座標） */
bool collect_sun_at(Game *g, int x, int y) {
    for (int i = 0; i < MAX_SUN; i++) {
        Sun *s = &g->suns[i];
        if (!s->active) continue;
        /* 簡易碰撞：滑鼠點到陽光範圍 */
        int dx = x - (int)s->x;
        int dy = y - (int)s->y;
        if (dx * dx + dy * dy < 30 * 30) {
            g->sun += s->value;
            s->active = false;
            return true;
        }
    }
    return false;
}

/* 暫停/繼續：在 PLAYING 與 PAUSED 之間切換
 * update_playing 在非 PLAYING 狀態會直接 return，所以暫停即凍結遊戲 */
void toggle_pause(Game *g) {
    if (g->state == STATE_PLAYING) {
        g->state = STATE_PAUSED;
    } else if (g->state == STATE_PAUSED) {
        g->state = STATE_PLAYING;
    }
}

/* ===== 殭屍生成 ===== */

void spawn_zombie(Game *g, ZombieType t, int row) {
    if (row < 0 || row >= ROWS) return;   /* 防御：無效列直接忽略 */
    int idx = find_inactive_zombie(g);
    if (idx < 0) return;

    Zombie *z = &g->zombies[idx];
    z->active = true;
    z->type = t;
    z->row = row;
    z->x = (float)(COLS * CELL_W);   /* 從右側外進入 */
    z->eating = false;
    z->animFrame = 0;

    /* 依類型設定屬性 */
    switch (t) {
        case ZOMBIE_NORMAL:
            z->hp = z->maxHp = 200;
            z->armorHp = 0;
            z->speed = 0.2f;
            z->damage = 1;
            break;
        case ZOMBIE_FLAG:
            z->hp = z->maxHp = 200;
            z->armorHp = 0;
            z->speed = 0.4f;
            z->damage = 1;
            break;
        case ZOMBIE_CONE:
            z->hp = z->maxHp = 200;
            z->armorHp = 370;
            z->speed = 0.2f;
            z->damage = 1;
            break;
        case ZOMBIE_BUCKET:
            z->hp = z->maxHp = 200;
            z->armorHp = 1100;
            z->speed = 0.2f;
            z->damage = 1;
            break;
        case ZOMBIE_BOSS:
            z->hp = z->maxHp = g->levels[g->currentLevel - 1].bossHp;
            z->armorHp = 0;
            z->speed = 0.1f;
            z->damage = 2;
            break;
    }
}

/* ===== 每幀更新（核心） ===== */

void update_playing(Game *g) {
    if (g->state != STATE_PLAYING) return;
    g->frameCount++;

    Level *lv = &g->levels[g->currentLevel - 1];

    /* --- 1. 植物行動 --- */
    for (int i = 0; i < MAX_PLANTS; i++) {
        Plant *p = &g->plants[i];
        if (!p->active) continue;

        if (p->type == PLANT_SUNFLOWER) {
            /* 生產陽光 */
            if (p->cooldown > 0) p->cooldown--;
            else {
                int si = find_inactive_sun(g);
                if (si >= 0) {
                    Sun *s = &g->suns[si];
                    s->active = true;
                    s->x = p->col * CELL_W + CELL_W / 2.0f;
                    s->y = p->row * CELL_H + CELL_H / 2.0f;
                    s->value = 25;
                    s->fromSky = false;
                    s->lifetime = 600;   /* 10 秒後消失 */
                }
                p->cooldown = 600;
            }
        }
        else if (p->type == PLANT_PEA_SHOOTER) {
            /* 同列有殭屍才發射 */
            bool target = false;
            for (int j = 0; j < MAX_ZOMBIES; j++) {
                Zombie *z = &g->zombies[j];
                if (z->active && z->row == p->row && z->x > p->col * CELL_W) {
                    target = true;
                    break;
                }
            }
            if (target) {
                if (p->cooldown > 0) p->cooldown--;
                else {
                    int pi = find_inactive_projectile(g);
                    if (pi >= 0) {
                        Projectile *pr = &g->projectiles[pi];
                        pr->active = true;
                        pr->row = p->row;
                        pr->x = (float)(p->col * CELL_W + CELL_W);
                        pr->y = p->row * CELL_H + CELL_H / 2.0f;
                        pr->speed = 5.0f;
                        pr->damage = 20;
                    }
                    p->cooldown = 90;
                }
            }
        }
        else if (p->type == PLANT_CHERRY_BOMB) {
            /* 櫻桃炸彈：引信倒數，歸零後 3x3 範圍爆炸 */
            if (p->cooldown > 0) {
                p->cooldown--;
            } else {
                /* 爆炸：對 3x3 範圍（列±1、欄±1）內所有殭屍造成 1800 傷害 */
                int minRow = p->row - 1, maxRow = p->row + 1;
                int minCol = p->col - 1, maxCol = p->col + 1;
                float minX = (float)(minCol * CELL_W);
                float maxX = (float)((maxCol + 1) * CELL_W);

                for (int j = 0; j < MAX_ZOMBIES; j++) {
                    Zombie *z = &g->zombies[j];
                    if (!z->active) continue;
                    if (z->row < minRow || z->row > maxRow) continue;
                    if (z->x < minX || z->x > maxX) continue;

                    /* 範圍傷害：先扣防具再扣血 */
                    int dmg = 1800;
                    if (z->armorHp > 0) {
                        z->armorHp -= dmg;
                        if (z->armorHp < 0) { z->hp += z->armorHp; z->armorHp = 0; }
                    } else {
                        z->hp -= dmg;
                    }
                    if (z->hp <= 0) {
                        z->active = false;
                        g->zombiesKilled++;
                    }
                }
                /* 炸彈自身消失 */
                p->active = false;
            }
        }
    }

    /* --- 2. 投射物移動與碰撞 --- */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *pr = &g->projectiles[i];
        if (!pr->active) continue;

        pr->x += pr->speed;

        /* 飛出視窗右側則移除 */
        if (pr->x > COLS * CELL_W + 50) {
            pr->active = false;
            continue;
        }

        /* 碰撞殭屍 */
        for (int j = 0; j < MAX_ZOMBIES; j++) {
            Zombie *z = &g->zombies[j];
            if (!z->active || z->row != pr->row) continue;

            int zx = (int)z->x;
            if (pr->x >= zx && pr->x <= zx + 60) {
                /* 命中：先扣防具再扣血 */
                if (z->armorHp > 0) {
                    z->armorHp -= pr->damage;
                    if (z->armorHp < 0) {
                        z->hp += z->armorHp;   /* 溢出傷害轉到血量 */
                        z->armorHp = 0;
                    }
                } else {
                    z->hp -= pr->damage;
                }
                pr->active = false;

                if (z->hp <= 0) {
                    z->active = false;
                    g->zombiesKilled++;
                }
                break;
            }
        }
    }

    /* --- 3. 殭屍移動與啃食 --- */
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        Zombie *z = &g->zombies[i];
        if (!z->active) continue;

        /* 找同列、前方最近的植物 */
        Plant *target = NULL;
        int targetCol = -1;
        for (int j = 0; j < MAX_PLANTS; j++) {
            Plant *p = &g->plants[j];
            if (!p->active || p->row != z->row) continue;
            /* 殭屍 x 座標落在該植物格子內 */
            int pLeft = p->col * CELL_W;
            int pRight = pLeft + CELL_W;
            if ((int)z->x >= pLeft && (int)z->x < pRight) {
                target = p;
                targetCol = p->col;
                break;
            }
        }

        if (target) {
            /* 啃食植物 */
            z->eating = true;
            target->hp -= z->damage;
            if (target->hp <= 0) {
                target->active = false;
            }
        } else {
            /* 移動 */
            z->eating = false;
            z->x -= z->speed;

            /* 到達最左側 → 遊戲結束 */
            if (z->x < -20) {
                g->state = STATE_GAME_OVER;
                return;
            }
        }
    }

    /* --- 4. 陽光更新（天上掉下來的） --- */
    /* 每 600 幀（10 秒）掉一個陽光 */
    if (g->frameCount % 600 == 0) {
        int si = find_inactive_sun(g);
        if (si >= 0) {
            Sun *s = &g->suns[si];
            s->active = true;
            s->x = (float)(rand() % (COLS * CELL_W));
            s->y = 0;
            s->value = 25;
            s->fromSky = true;
            s->lifetime = 600;
        }
    }
    for (int i = 0; i < MAX_SUN; i++) {
        Sun *s = &g->suns[i];
        if (!s->active) continue;
        /* 天上掉下來的陽光：慢慢往下掉，落地後停住等玩家收集 */
        if (s->fromSky && s->y < (float)(ROWS * CELL_H - 30)) {
            s->y += 1.5f;
        }
        if (s->lifetime > 0) s->lifetime--;
        else s->active = false;
    }

    /* --- 5. 波次生成 --- */
    /* 用 zombieBudget 控制：每 spawnInterval 幀生成一隻，直到預算用完。
     * 已生成數直接由 frameCount 推算，不用靜態變數——
     * 換關（load_level 重置 frameCount）或多個 Game 實例都不會互相干擾 */
    int waveSpawned = (int)(g->frameCount / lv->spawnInterval);
    if (waveSpawned > lv->zombieBudget) waveSpawned = lv->zombieBudget;

    if (waveSpawned >= 1 && waveSpawned <= lv->zombieBudget &&
        g->frameCount % lv->spawnInterval == 0) {

        ZombieType t = ZOMBIE_NORMAL;
        /* 依關卡進度決定種類（waveSpawned 從 1 起算） */
        int progress = waveSpawned * 100 / lv->zombieBudget;
        if (g->currentLevel >= 2 && progress > 30) t = ZOMBIE_CONE;
        if (g->currentLevel >= 3 && progress > 60) t = ZOMBIE_BUCKET;
        /* 旗幟殭屍：波次中間固定出一隻
         * （修正：舊寫法 progress == 50 在預算 15、25 時永遠湊不到，旗幟殭屍不會出現） */
        if (waveSpawned == lv->zombieBudget / 2) t = ZOMBIE_FLAG;

        int row = rand() % ROWS;
        spawn_zombie(g, t, row);
    }

    /* --- 6. Boss 生成（波次預算用完、場上清空之後） --- */
    /* 條件：波次已結束 + 場上無殭屍 + Boss 尚未被擊殺
     * （zombiesKilled 達 budget+1 代表 Boss 已死，避免重複生成） */
    if (waveSpawned >= lv->zombieBudget &&
        count_active_zombies(g) == 0 &&
        g->zombiesKilled < lv->zombieBudget + 1) {
        spawn_zombie(g, ZOMBIE_BOSS, ROWS / 2);
    }

    /* --- 7. 關卡完成判定 --- */
    if (check_level_clear(g)) {
        g->state = STATE_LEVEL_CLEAR;
    }
}

bool check_level_clear(Game *g) {
    Level *lv = &g->levels[g->currentLevel - 1];

    /* 條件：所有殭屍（含 Boss）都消滅，且波次已結束 */
    if (count_active_zombies(g) > 0) return false;

    /* Boss 是否已出現過：用 zombiesKilled 是否 >= budget+1 判斷 */
    if (g->zombiesKilled < lv->zombieBudget + 1) return false;

    return true;
}

bool next_level(Game *g) {
    /* 最後一關破關 → 遊戲勝利 */
    if (g->currentLevel >= MAX_LEVELS) {
        g->state = STATE_GAME_CLEAR;
        return false;
    }

    /* 載入下一關並回到遊戲中 */
    load_level(g, g->currentLevel + 1);
    return true;
}

/* 關卡選擇：從主選單直接進入指定關卡（關卡選擇畫面使用）
 * levelId 必須在 1~MAX_LEVELS 之間，否則回傳 false 不改變遊戲狀態 */
bool select_level(Game *g, int levelId) {
    if (levelId < 1 || levelId > MAX_LEVELS) return false;
    load_level(g, levelId);
    return true;
}
