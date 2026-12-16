/*
 * game.h - 植物大戰殭屍 (C + SDL2)
 * 共用法標頭：常數、枚舉、結構、函式宣告
 * 分支：feature/objects（物件設計）
 */
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

/* SDL 依賴：只有渲染/音效分支才需要定義 USE_SDL
 * logic / objects / story 分支 pure C 即可編譯 */
#ifdef USE_SDL
/* 告訴 SDL 我們自己提供 main()，不要把 main 巨集換成 SDL_main
 * （否則連結器會找不到進入點，除非另外連結 SDL2main.lib） */
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#endif

/* ===== 棋盤與全域常數 ===== */
#define COLS            9        /* 棋盤欄數 */
#define ROWS            5        /* 棋盤列數 */
#define CELL_W          80       /* 儲存格寬（像素） */
#define CELL_H          100      /* 儲存格高（像素） */
#define WINDOW_W        (COLS * CELL_W + 200)  /* 視窗寬（含左側工具列） */
#define WINDOW_H        (ROWS * CELL_H + 100)  /* 視窗高（含上方狀態列） */
#define FPS             60

#define MAX_LEVELS      5        /* 五個關卡 */
#define MAX_PLANTS      50       /* 植物槽上限：棋盤 9x5=45 格，30 是不夠的（右三欄種滿會無聲失敗） */
#define MAX_ZOMBIES     40
#define MAX_PROJECTILES 100
#define MAX_SUN         20

/* ===== 遊戲狀態 ===== */
typedef enum {
    STATE_MENU,          /* 主選單 */
    STATE_STORY,         /* 劇情演出 */
    STATE_PLAYING,       /* 遊戲中 */
    STATE_PAUSED,        /* 暫停 */
    STATE_LEVEL_CLEAR,   /* 過關 */
    STATE_GAME_OVER,     /* 失敗 */
    STATE_GAME_CLEAR     /* 全破（五關全過） */
} GameState;

/* ===== 植物 ===== */
typedef enum {
    PLANT_NONE = 0,
    PLANT_SUNFLOWER,     /* 向日葵：生產陽光 */
    PLANT_PEA_SHOOTER,   /* 豌豆射手：基本攻擊 */
    PLANT_WALL_NUT,      /* 堅果：阻擋 */
    PLANT_CHERRY_BOMB,   /* 櫻桃炸彈：範圍爆炸 */
    PLANT_COUNT
} PlantType;

typedef struct {
    bool     active;
    PlantType type;
    int      row, col;       /* 所在格子 */
    int      hp;
    int      maxHp;
    int      cooldown;       /* 攻擊/生產冷卻（影格數） */
    int      cost;           /* 陽光消耗 */
    int      animFrame;      /* 動畫影格 */
} Plant;

/* ===== 殭屍 ===== */
typedef enum {
    ZOMBIE_NONE = 0,
    ZOMBIE_NORMAL,        /* 一般殭屍 */
    ZOMBIE_FLAG,          /* 旗幟殭屍（速度快） */
    ZOMBIE_CONE,          /*  Cone 頭殭屍 */
    ZOMBIE_BUCKET,        /* 鐵桶殭屍 */
    ZOMBIE_BOSS,          /* 關卡 Boss（每關不同） */
    ZOMBIE_COUNT
} ZombieType;

typedef struct {
    bool       active;
    ZombieType type;
    int        row;         /* 所在列 */
    float      x;           /* 像素座標（X 軸連續移動） */
    int        hp;
    int        maxHp;
    int        armorHp;     /* 防具（Cone/鐵桶）額外血量 */
    float      speed;       /* 移動速度（像素/影格） */
    int        damage;      /* 啃食傷害 */
    bool       eating;      /* 正在啃食植物 */
    int        animFrame;
    bool       isBoss;      /* 是否為本關 Boss：血量取關卡表 bossHp、繪製時加 BOSS 標示 */
} Zombie;

/* ===== 投射物（豌豆等） ===== */
typedef struct {
    bool  active;
    int   row;
    float x, y;
    float speed;
    int   damage;
} Projectile;

/* ===== 陽光 ===== */
typedef struct {
    bool  active;
    float x, y;
    int   value;
    bool  fromSky;      /* 天上掉下來的 vs 向日葵生產的 */
    int   lifetime;     /* 剩餘存在時間（影格） */
    int   sourcePlant;  /* 生產這顆陽光的植物索引（天上掉落的 = -1）。
                         * 向日葵的陽光被領取時，用這個索引把該株向日葵的
                         * 生產計時重新起算（見 logic.c 的 collect_sun_at）。 */
} Sun;

/* ===== 關卡定義 ===== */
typedef struct {
    int  levelId;                 /* 1~5 */
    char name[64];                /* 關卡名稱（劇情分支填入） */
    int  zombieBudget;            /* 本關殭屍總數 */
    int  spawnInterval;           /* 殭屍生成間隔（影格） */
    ZombieType enemies[5];        /* 本關出現的敵人種類（第 1 關 1 種 … 第 5 關 5 種，Boss 算在其中） */
    int  enemyCount;              /* enemies 有效筆數（1~5） */
    ZombieType bossType;          /* 本關 Boss */
    int  bossHp;                  /* Boss 血量 */
    PlantType unlockable[4];      /* 本關可使用的植物（目前 4 種全開；之後新增植物再擴充） */
} Level;

/* ===== 遊戲全域狀態 ===== */
typedef struct {
    GameState state;
    int       currentLevel;              /* 目前關卡 1~5 */
    int       sun;                       /* 陽光資源 */
    int       selectedPlant;             /* 選中的植物（PLANT_*） */
    bool      shovelMode;                /* 鏟子模式：開啟時點植物即挖除（與選植物互斥） */
    int       zombiesKilled;
    Plant     plants[MAX_PLANTS];
    Zombie    zombies[MAX_ZOMBIES];
    Projectile projectiles[MAX_PROJECTILES];
    Sun       suns[MAX_SUN];
    Level     levels[MAX_LEVELS];
    unsigned int frameCount;              /* 已執行影格數 */
    char       notice[64];                /* 暫時的提示訊息（如「陽光不足」），0 幀數倒數歸零後隱藏 */
    int        noticeTimer;               /* 提示訊息剩餘顯示幀數（0 = 不顯示） */
} Game;

/* ===== 函式宣告（依分支實作） ===== */

/* objects 分支：物件定義與初始化 */
void game_init(Game *g);
void load_level(Game *g, int levelId);
const char *plant_name(PlantType t);
const char *zombie_name(ZombieType t);

/* objects 分支：資料表查詢（供 logic / art-audio 分支取用物件屬性）
 * 回傳內建模板指標，呼叫端唯讀使用；無效類型回傳 NULL */
const Plant  *plant_template(PlantType t);
const Zombie *zombie_template(ZombieType t);

/* logic 分支：遊戲邏輯 */
void game_loop(Game *g);
void update_playing(Game *g);
int  plant_cost(PlantType t);           /* 取得植物造價（無效回傳 -1） */
void toggle_pause(Game *g);            /* 暫停/繼續（PLAYING <-> PAUSED） */
void spawn_zombie(Game *g, ZombieType t, int row);
void place_plant(Game *g, PlantType t, int row, int col);
bool remove_plant(Game *g, int row, int col);  /* 鏟子挖除植物（不退陽光）；回傳是否挖到 */
bool check_level_clear(Game *g);
bool next_level(Game *g);          /* 進入下一關（回傳是否成功） */
bool select_level(Game *g, int levelId); /* 關卡選擇：直接跳到指定關卡 */
bool collect_sun_at(Game *g, int x, int y);  /* 收集陽光 */

/* art-audio 分支：SDL2 渲染與音效（僅 USE_SDL 時編譯） */
#ifdef USE_SDL
bool render_init(void);               /* 初始化渲染（SDL2_ttf 中文字型；無 TTF 回傳 false） */
void render(Game *g, SDL_Renderer *ren);
#endif
bool audio_init(void);
void play_sound(const char *name);

/* story 分支：劇情 */
void show_story(Game *g, int levelId);   /* 啟動關卡開場劇情（狀態切到 STATE_STORY） */
void story_boss_enter(Game *g);          /* Boss 出場演出：logic.c 在每關首次生成 Boss 前呼叫 */
bool story_next(Game *g);                /* 推進下一句；播完回傳 false 並切回 STATE_PLAYING */
const char *story_speaker(void);         /* 目前說話者；無劇情播放回傳 NULL（供 render.c） */
const char *story_text(void);            /* 目前台詞內容；無劇情播放回傳 NULL（供 render.c） */
bool story_is_boss_phase(void);          /* 目前是否為 Boss 出場段落（供 render.c 套 Boss 樣式） */
const char *story_boss_name(void);       /* 目前關卡 Boss 名稱；無進行中關卡回傳 NULL */
int story_line_index(void);              /* 目前第幾句（0 起）；無劇情回傳 -1 */
int story_line_count(void);              /* 目前階段句數；無劇情回傳 0 */

#endif /* GAME_H */
