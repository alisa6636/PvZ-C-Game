/*
 * logic.c - 遊戲邏輯（feature/logic 分支）
 * 純 C 實作，不依賴 SDL2，可獨立編譯測試
 * 負責：主更新迴圈、殭屍移動、碰撞、波次生成、5 關流程
 */
#define _CRT_SECURE_NO_WARNINGS
#include "game.h"
#include <stdlib.h>   /* rand：殭屍列、陽光位置隨機 */
#include <string.h>   /* strncpy：提示訊息 */

/* ===== 波次生成「越打越快」的調參（只在 logic.c 內部使用） =====
 * 關卡後段的殭屍生成間隔會線性縮短，讓關卡尾聲更有壓力。
 * 想調整手感，改這兩個數字即可： */
#define SPAWN_RAMP_PERCENT 50   /* 關卡後段生成間隔最多縮短 50%（0=固定間隔） */
#define MIN_SPAWN_INTERVAL  30  /* 生成間隔下限（幀），避免後期快到不合理 */
#define ZOMBIE_SPEED_SCALE  0.75f /* 殭屍速度統一倍率：全部殭屍（含 Boss）同時乘上此值，
                                   * 1.0 = 不變、0.75 = 全部慢 25%。要調整手感只改這一個數 */

/* ===== 陽光生成調參（只在 logic.c 內部使用） =====
 * 想調整陽光手感，改這兩個數字即可（1 秒 = 60 幀）： */
#define SKY_SUN_INTERVAL     480   /* 天上掉陽光的間隔：480 幀 = 8 秒（Daisy 平衡調整） */
#define SUNFLOWER_INTERVAL   480   /* 向日葵產陽光的間隔：480 幀 = 8 秒（Daisy 平衡調整） */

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

/* 殭屍「腳趾」的棋盤本地 x 座標。
 * 繪製時殭屍圖形以 (z->x + CELL_W/2) 為中心、腳畫在中心正下方，
 * 所以「站在哪一格」要用腳趾位置判定，而不是 z->x 本身
 * （z->x 約在殭屍手部/身體左側，會比實際腳的位置偏左半格）。 */
static int zombie_foot_x(const Zombie *z) {
    return (int)z->x + CELL_W / 2;
}

/* 檢查指定格子上是否有「活的殭屍」用腳踩著。
 * 以腳趾座標換算成欄位後比對：腳趾落在該欄才算「站在」該格。
 * 用途：place_plant 擋掉「種在殭屍腳下」的操作，避免白白耗陽光。 */
static bool is_zombie_on_cell(Game *g, int row, int col) {
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        Zombie *z = &g->zombies[i];
        if (!z->active || z->row != row) continue;
        int zx = zombie_foot_x(z);
        if (zx >= col * CELL_W && zx < (col + 1) * CELL_W) {
            return true;
        }
    }
    return false;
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

/* ===== 物件初始化 =====
 * game_init / load_level / plant_name / zombie_name 已移至 objects.c
 * （feature/objects 分支為權威版本，避免重複定義） */

/* ===== 玩家操作 ===== */

/* 取得植物造價（陽光消耗）；無效植物回傳 -1
 * 集中管理造價，place_plant 與 UI（art-audio 分支）都參考這裡 */
int plant_cost(PlantType t) {
    switch (t) {
        case PLANT_SUNFLOWER:   return 50;
        case PLANT_PEA_SHOOTER: return 100;
        case PLANT_WALL_NUT:    return 50;
        case PLANT_CHERRY_BOMB: return 200;
        default:                return -1;
    }
}

/* 設定暫時的提示訊息（顯示約 2 秒 = 120 幀）；供 place_plant 等失敗時給玩家反饋 */
static void set_notice(Game *g, const char *msg) {
    if (g == NULL || msg == NULL) return;
    strncpy(g->notice, msg, sizeof(g->notice) - 1);
    g->notice[sizeof(g->notice) - 1] = '\0';
    g->noticeTimer = 120;
}

void place_plant(Game *g, PlantType t, int row, int col) {
    if (g->state != STATE_PLAYING) return;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return;
    if (!is_cell_empty(g, row, col)) {
        set_notice(g, "This cell is occupied!");
        return;
    }
    /* 殭屍站在這格：不給種（避免種下去立刻被啃、白扣陽光） */
    if (is_zombie_on_cell(g, row, col)) {
        set_notice(g, "A zombie is standing here!");
        return;
    }

    /* 陽光照射消耗檢查（造價統一由 plant_cost 提供） */
    int cost = plant_cost(t);
    if (cost < 0) return;
    if (g->sun < cost) {
        set_notice(g, "Not enough sun!");
        return;
    }

    int idx = find_inactive_plant(g);
    if (idx < 0) {
        set_notice(g, "No space left to plant!");
        return;
    }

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
            p->cooldown = SUNFLOWER_INTERVAL;   /* 種下後先等一個間隔再產第一顆 */
            break;
        case PLANT_PEA_SHOOTER:
            p->hp = p->maxHp = 300;
            p->cooldown = 90;       /* 每 1.5 秒發射 */
            break;
        case PLANT_WALL_NUT:
            p->hp = p->maxHp = 2000;   /* 調硬：1000 → 2000（與 objects.c 同步） */
            break;
        case PLANT_CHERRY_BOMB:
            p->hp = p->maxHp = 1;   /* 爆炸後消失 */
            p->cooldown = 60;       /* 引信：60 幀（1 秒）後爆炸 */
            break;
    }
    p->cost = cost;
}

/* 鏟子挖除植物：把該格的植物移除（槽位釋放），陽光照原版規則不退。
 * 回傳是否真的挖到植物；沒挖到時給提示，讓玩家知道點了什麼。 */
bool remove_plant(Game *g, int row, int col) {
    if (g->state != STATE_PLAYING) return false;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return false;
    for (int i = 0; i < MAX_PLANTS; i++) {
        Plant *p = &g->plants[i];
        if (p->active && p->row == row && p->col == col) {
            p->active = false;
            set_notice(g, "Plant removed!");
            return true;
        }
    }
    set_notice(g, "Nothing to dig here!");
    return false;
}

/* 收集陽光（輸入層呼叫，傳入棋盤本地座標）。
 * 回傳是否真的領到陽光。若是向日葵產的陽光，領走後會把該株
 * 向日葵的生產計時重新起算（「領取之後重新計時」）。 */
bool collect_sun_at(Game *g, int x, int y) {
    for (int i = 0; i < MAX_SUN; i++) {
        Sun *s = &g->suns[i];
        if (!s->active) continue;
        /* 簡易碰撞：滑鼠點到陽光範圍（半徑 40 像素，比較容易點到） */
        int dx = x - (int)s->x;
        int dy = y - (int)s->y;
        if (dx * dx + dy * dy < 40 * 40) {
            g->sun += s->value;
            /* 向日葵的陽光：領走後讓這株向日葵重新計時 */
            if (s->sourcePlant >= 0 && s->sourcePlant < MAX_PLANTS) {
                Plant *src = &g->plants[s->sourcePlant];
                if (src->active && src->type == PLANT_SUNFLOWER) {
                    src->cooldown = SUNFLOWER_INTERVAL;
                }
            }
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
    z->isBoss = false;               /* 一般生成都不是 Boss；關卡 Boss 由 Boss 生成段另外標記 */

    /* 依類型設定屬性 */
    switch (t) {
        case ZOMBIE_NORMAL:
            z->hp = z->maxHp = 200;
            z->armorHp = 0;
            z->speed = 0.12f;   /* 放慢：0.2 → 0.12 */
            z->damage = 1;
            break;
        case ZOMBIE_FLAG:
            z->hp = z->maxHp = 200;
            z->armorHp = 0;
            z->speed = 0.24f;   /* 放慢：0.4 → 0.24 */
            z->damage = 1;
            break;
        case ZOMBIE_CONE:
            z->hp = z->maxHp = 200;
            z->armorHp = 160;   /* 調弱：370 → 160（與 objects.c 同步） */
            z->speed = 0.12f;   /* 放慢：0.2 → 0.12 */
            z->damage = 1;
            break;
        case ZOMBIE_BUCKET:
            z->hp = z->maxHp = 200;
            z->armorHp = 300;   /* 調弱：1100 → 500 → 300（與 objects.c 同步） */
            z->speed = 0.12f;   /* 放慢：0.2 → 0.12 */
            z->damage = 1;
            break;
        case ZOMBIE_BOSS:
            z->hp = z->maxHp = g->levels[g->currentLevel - 1].bossHp;
            z->armorHp = 0;
            z->speed = 0.06f;   /* 放慢：0.1 → 0.06 */
            z->damage = 2;
            break;
    }

    /* 統一速度倍率：所有種類（含 Boss）一起套用同一個倍率，
     * 維持「旗幟比一般快、Boss 最慢」的相對比例不變 */
    z->speed *= ZOMBIE_SPEED_SCALE;
}

/* ===== 每幀更新（核心） ===== */

void update_playing(Game *g) {
    if (g->state != STATE_PLAYING) return;
    g->frameCount++;

    /* 提示訊息倒數（顯示完畢自動隱藏） */
    if (g->noticeTimer > 0) g->noticeTimer--;

    /* Boss 出場演出記錄（每關只播一次）：
     * load_level 會把 frameCount 歸零，重置記錄讓重試關卡時演出重播 */
    static int bossStoryLevel = 0;
    if (g->frameCount <= 1) bossStoryLevel = 0;

    Level *lv = &g->levels[g->currentLevel - 1];

    /* --- 1. 植物行動 --- */
    for (int i = 0; i < MAX_PLANTS; i++) {
        Plant *p = &g->plants[i];
        if (!p->active) continue;

        if (p->type == PLANT_SUNFLOWER) {
            /* 生產陽光。
             * 規則「領取之後重新計時」：這株向日葵已經有一顆還沒被
             * 領走的陽光時，就不再產新的；等那顆被領走後（collect_sun_at
             * 會把冷卻重設），才重新計時產下一顆。 */
            if (p->cooldown > 0) {
                p->cooldown--;
            } else {
                bool hasPending = false;
                for (int k = 0; k < MAX_SUN; k++) {
                    if (g->suns[k].active && g->suns[k].sourcePlant == i) {
                        hasPending = true;
                        break;
                    }
                }
                if (!hasPending) {
                    int si = find_inactive_sun(g);
                    if (si >= 0) {
                        Sun *s = &g->suns[si];
                        s->active = true;
                        s->x = p->col * CELL_W + CELL_W / 2.0f;
                        s->y = p->row * CELL_H + CELL_H / 2.0f;
                        s->value = 25;
                        s->fromSky = false;
                        s->lifetime = 750;   /* 12.5 秒後消失（Daisy 平衡調整） */
                        s->sourcePlant = i;  /* 記下是哪株向日葵產的 */
                    }
                    p->cooldown = SUNFLOWER_INTERVAL;
                }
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
            /* 櫻桃炸彈：引信倒數，歸零後 3x3 九宮格範圍爆炸 */
            if (p->cooldown > 0) {
                p->cooldown--;
            } else {
                /* 爆炸：3x3 九宮格＝櫻桃所在格＋周圍八格（含對角），
                 * 對範圍內所有殭屍造成 400 傷害。 */
                for (int j = 0; j < MAX_ZOMBIES; j++) {
                    Zombie *z = &g->zombies[j];
                    if (!z->active) continue;
                    int footX = zombie_foot_x(z);
                    int zCol = footX / CELL_W;          /* 腳趾落在哪一欄 */
                    int dRow = z->row - p->row;
                    int dCol = zCol - p->col;
                    bool near = (dRow >= -1 && dRow <= 1) && (dCol >= -1 && dCol <= 1);
                    if (!near) continue;

                    /* 範圍傷害：先扣防具再扣血 */
                    int dmg = 400;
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
            /* 櫻桃炸彈是炸藥，殭屍無法啃食（引信結束必定爆炸） */
            if (p->type == PLANT_CHERRY_BOMB) continue;
            /* 殭屍腳趾座標落在該植物格子內（腳踩到才啃） */
            int pLeft = p->col * CELL_W;
            int pRight = pLeft + CELL_W;
            int footX = zombie_foot_x(z);
            if (footX >= pLeft && footX < pRight) {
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
    /* 每 SKY_SUN_INTERVAL 幀掉一個陽光 */
    if (g->frameCount % SKY_SUN_INTERVAL == 0) {
        int si = find_inactive_sun(g);
        if (si >= 0) {
            Sun *s = &g->suns[si];
            s->active = true;
            s->x = (float)(rand() % (COLS * CELL_W));
            s->y = 0;
            s->value = 25;
            s->fromSky = true;
            s->lifetime = 750;
            s->sourcePlant = -1;    /* 天上掉的不屬於任何植物 */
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

    /* --- 5. 波次生成（前期慢、後期快） --- */
    /* 用 zombieBudget 控制總數；但生成間隔不再是固定值——
     * 進度越深（已生成越多），下一隻的間隔越短，關卡尾聲因此越打越快。
     * 已生成數直接由 frameCount 逐隻累加推算，不用靜態變數——
     * 換關（load_level 重置 frameCount）或多個 Game 實例都不會互相干擾。
     *
     * 做法：從第 1 隻開始，依「目前已生成進度」算出下一隻的間隔並累加生成幀，
     * 一旦累加結果超過目前幀數就停止；恰好等於目前幀數的那一隻就是在這幀生成。 */
    int waveSpawned = 0;              /* 到目前幀為止已生成幾隻 */
    int spawnFrame = 0;               /* 下一隻的生成幀（逐隻累加） */
    bool spawnThisFrame = false;      /* 這一幀是否恰好生成 */

    while (waveSpawned < lv->zombieBudget) {
        /* 已生成 waveSpawned 隻 → 進度 waveSpawned/budget；
         * 進度越深，下一隻的間隔越短（線性縮短，最多縮到 (1-RAMP) 倍） */
        int interval = lv->spawnInterval
                     - lv->spawnInterval * SPAWN_RAMP_PERCENT * waveSpawned
                       / (100 * lv->zombieBudget);
        if (interval < MIN_SPAWN_INTERVAL) interval = MIN_SPAWN_INTERVAL;

        int nextFrame = spawnFrame + interval;
        if (nextFrame > (int)g->frameCount) break;   /* 下一隻還沒到，停止累加 */
        spawnFrame = nextFrame;
        waveSpawned++;
        if (spawnFrame == (int)g->frameCount) spawnThisFrame = true;
    }

    if (spawnThisFrame) {
        /* 依關卡定義的 enemies[] 決定殭屍種類（對齊 story 分支規則）：
         * enemies[] 由弱到強排列，「依生成進度」遞進選敵——
         * 關卡前期（進度低）用前面的弱敵人，後期（進度高）才遞進到
         * 後面的強敵人，讓每關有「先易後難」的漸進壓力曲線。
         * （例：第 1 關 enemies={一般,旗幟}，前幾波一般殭屍、最後才來旗幟。） */
        ZombieType t = ZOMBIE_NORMAL;
        if (lv->enemyCount > 0) {
            int idx = 0;
            if (lv->enemyCount > 1 && lv->zombieBudget > 0) {
                /* waveSpawned 已含這一隻（第一隻=1），減 1 得 0-based 進度；
                 * 映射到 [0, enemyCount-1]：進度 0% → enemies[0]，
                 * 進度接近 100% → enemies[enemyCount-1] */
                int progress = (waveSpawned - 1) * 100 / lv->zombieBudget;
                idx = progress * lv->enemyCount / 100;
                if (idx >= lv->enemyCount) idx = lv->enemyCount - 1;
            }
            t = lv->enemies[idx];
        }

        int row = rand() % ROWS;
        spawn_zombie(g, t, row);
    }

    /* --- 6. Boss 生成（波次預算用完、場上清空之後） --- */
    /* 條件：波次已結束 + 場上無殭屍 + Boss 尚未被擊殺
     * （zombiesKilled 達 budget+1 代表 Boss 已死，避免重複生成） */
    if (waveSpawned >= lv->zombieBudget &&
        count_active_zombies(g) == 0 &&
        g->zombiesKilled < lv->zombieBudget + 1) {
        /* Boss 出場演出（做法 A）：每關只播一次。
         * story_boss_enter() 會把狀態切到 STATE_STORY，本函式暫停更新；
         * 台詞播完後 story_next() 切回 STATE_PLAYING，
         * 下一幀走 else 分支才真正生成 Boss。
         * （沒有劇情在播放時 story_boss_enter 不做任何事，下一幀照常生成） */
        if (bossStoryLevel != g->currentLevel) {
            bossStoryLevel = g->currentLevel;
            story_boss_enter(g);
        } else {
            spawn_zombie(g, lv->bossType, ROWS / 2);
            /* 幫 Boss 套用關卡表的 bossHp 並標記 isBoss：
             * 第 1~4 關的 Boss 種類與一般殭屍相同（旗幟/鐵桶/Cone），
             * spawn_zombie 只對 ZOMBIE_BOSS 套用 bossHp，若不在這裡補，
             * Boss 只有 200 滴血、跟一般殭屍一模一樣（玩家感覺不到 Boss 出現）。
             * （此條件保證場上已清空，剛生成的唯一一隻 active 殭屍就是 Boss） */
            for (int i = 0; i < MAX_ZOMBIES; i++) {
                if (g->zombies[i].active) {
                    g->zombies[i].isBoss = true;
                    g->zombies[i].hp = g->zombies[i].maxHp = lv->bossHp;
                    break;
                }
            }
            /* Boss 出場同時派出 3 隻護衛殭屍（Boss 所在列與上下相鄰列），
             * 讓 Boss 戰更有壓力：玩家需同時防守多條路線 */
            int bossRow = ROWS / 2;
            for (int k = -1; k <= 1; k++) {
                int r = bossRow + k;
                if (r < 0) r = 0;
                if (r >= ROWS) r = ROWS - 1;
                spawn_zombie(g, ZOMBIE_NORMAL, r);
            }
        }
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
