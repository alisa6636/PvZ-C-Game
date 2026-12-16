/*
 * story.c - 劇情腳本、對話框資料、Boss 出場演出
 * 分支：feature/story
 *
 * 設計原則：
 * - 純 C 實作，不畫圖、不處理鍵盤（繪圖由 render.c、按鍵由主迴圈負責）。
 * - 本檔提供「劇本資料」與「播放狀態機」，透過函式讓其他分支
 *   取得目前台詞、說話者與播放進度。
 * - Boss 採「做法 A」：logic.c 在每關第一次生成 Boss 前呼叫
 *   story_boss_enter()，對話播完（story_next 回傳 false）後
 *   再繼續生成 Boss。
 */
#define _CRT_SECURE_NO_WARNINGS
#include <string.h>
#include "game.h"

/* ===== 劇情資料結構 ===== */

/* 一句對話：說話者 + 內容 */
typedef struct {
    char speaker[32];
    char text[128];
} StoryLine;

/* 一關的完整劇情：關卡名稱、開場對話、Boss 名稱與出場台詞 */
typedef struct {
    char      title[64];              /* 關卡名稱（填入 Level.name） */
    StoryLine intro[6];               /* 開場對話 */
    char      bossName[32];           /* Boss 稱號 */
    StoryLine bossIntro[3];           /* Boss 出場台詞 */
} LevelStory;

/* ===== 五關劇情腳本 ===== */
static const LevelStory STORIES[MAX_LEVELS] = {
    /* 第 1 關：夜色警報 */
    {
        "夜色警報",
        {
            { "旁白",     "夜幕低垂，安靜的後院傳來陣陣騷動。" },
            { "Crazy Dave", "不好了！殭屍趁著夜色摸上門了！" },
            { "旁白",     "第一波殭屍正緩慢逼近，但數量不少。" },
            { "Crazy Dave", "種向日葵生產陽光，用豌豆射手守住後院！" }
        },
        "旗幟殭屍頭目",
        {
            { "旗幟殭屍頭目", "跟我來！人類的腦子，都是我們的！" },
            { "旁白",         "拿著旗子的殭屍，比一般殭屍跑得更快。" }
        }
    },
    /* 第 2 關：溫室停電 */
    {
        "溫室停電",
        {
            { "旁白",     "入夜，溫室突然停電，黑暗籠罩了所有植物。" },
            { "Crazy Dave", "糟糕！停電了，殭屍趁亂摸了進來！" },
            { "旁白",     "這批殭屍帶著奇怪的防具，硬度可不一般。" },
            { "Crazy Dave", "用堅果擋在前排，千萬別讓它們靠近溫室！" }
        },
        "鐵桶王",
        {
            { "鐵桶王", "頭上的鐵桶，可是刀槍不入的！" },
            { "旁白",   "頭頂鐵桶的殭屍，防禦力高得驚人。" }
        }
    },
    /* 第 3 關：積水步道 */
    {
        "積水步道",
        {
            { "旁白",     "大雨過後的步道積了水，殭屍涉水而來。" },
            { "Crazy Dave", "殭屍越來越多了，還出現了戴 Cone 頭的新品種！" },
            { "旁白",     "積水拖慢了植物的布置，時間變得緊張。" },
            { "Crazy Dave", "關鍵時刻，就用櫻桃炸彈開路！" }
        },
        "錐頭巨無霸",
        {
            { "錐頭巨無霸", "我的 Cone 頭很堅硬，你打不碎的！" },
            { "旁白",       "體型巨大的 Cone 頭殭屍，比平常更耐打。" }
        }
    },
    /* 第 4 關：屋頂斷訊 */
    {
        "屋頂斷訊",
        {
            { "旁白",     "屋頂的無線電斷訊了，只剩殭屍的嘶吼聲。" },
            { "Crazy Dave", "殭屍一波接一波，這次來勢洶洶！" },
            { "旁白",     "通訊中斷，叫援兵是不可能了，只能靠自己。" },
            { "Crazy Dave", "撐住！黎明就快來了！" }
        },
        "旗幟大隊長",
        {
            { "旗幟大隊長", "衝啊！一波一波，把他們淹沒！" },
            { "旁白",       "旗幟殭屍率領整批殭屍，展開全面攻勢。" }
        }
    },
    /* 第 5 關：黎明前線 */
    {
        "黎明前線",
        {
            { "旁白",     "最後一夜，殭屍王親自率領精英部隊出擊。" },
            { "Crazy Dave", "這是最後一戰！你的身後，就是你的家！" },
            { "旁白",     "所有植物集結完畢，決戰時刻到來。" },
            { "Crazy Dave", "為了黎明，全軍出擊！" }
        },
        "殭屍王",
        {
            { "殭屍王", "小草們，這個後院，將是我的宴會場！" },
            { "旁白",   "最終 Boss 現身，黎明或毀滅，就在此一舉！" }
        }
    }
};

/* ===== 播放狀態機 ===== */

/* 劇情階段 */
typedef enum {
    STORY_PHASE_NONE = 0,   /* 沒有劇情在播放 */
    STORY_PHASE_INTRO,      /* 開場對話 */
    STORY_PHASE_BOSS        /* Boss 出場對話 */
} StoryPhase;

static int        storyLevelId    = 0;               /* 目前播放的關卡 1~5 */
static StoryPhase storyPhase      = STORY_PHASE_NONE;
static int        storyLineIndex  = 0;               /* 目前句索引（0 起） */

/* 取得指定關卡的劇情資料；levelId 不在 1~MAX_LEVELS 回傳 NULL */
static const LevelStory *get_story(int levelId)
{
    if (levelId < 1 || levelId > MAX_LEVELS) {
        return NULL;
    }
    return &STORIES[levelId - 1];
}

/* 計算對話陣列中實際填寫的句數（空說話者或空台詞視為結尾） */
static int count_lines(const StoryLine *lines, int capacity)
{
    int i;

    for (i = 0; i < capacity; i++) {
        if (lines[i].speaker[0] == '\0' || lines[i].text[0] == '\0') {
            break;
        }
    }
    return i;
}

/* 目前階段的實際句數；沒有劇情在播放回傳 0 */
static int current_phase_count(const LevelStory *story)
{
    if (story == NULL || storyPhase == STORY_PHASE_NONE) {
        return 0;
    }
    if (storyPhase == STORY_PHASE_INTRO) {
        return count_lines(story->intro,
                           (int)(sizeof(story->intro) / sizeof(story->intro[0])));
    }
    return count_lines(story->bossIntro,
                       (int)(sizeof(story->bossIntro) / sizeof(story->bossIntro[0])));
}

/* ===== 對外介面 ===== */

/*
 * 啟動指定關卡的開場劇情：
 * 把關卡名稱填入 g->levels[]，狀態切到 STATE_STORY，從第一句開始播放。
 * levelId 無效（非 1~MAX_LEVELS）或 g 為 NULL 時不做任何事。
 */
void show_story(Game *g, int levelId)
{
    const LevelStory *story;

    if (g == NULL) {
        return;
    }
    story = get_story(levelId);
    if (story == NULL) {
        return;
    }

    /* 填入關卡名稱（game.h：Level.name 由劇情分支填入） */
    strncpy(g->levels[levelId - 1].name, story->title,
            sizeof(g->levels[levelId - 1].name) - 1);
    g->levels[levelId - 1].name[sizeof(g->levels[levelId - 1].name) - 1] = '\0';

    storyLevelId   = levelId;
    storyPhase     = STORY_PHASE_INTRO;
    storyLineIndex = 0;
    g->state       = STATE_STORY;
}

/*
 * 推進到下一句對話（玩家按鍵後由主迴圈呼叫）。
 * 還有下一句回傳 true；最後一句播完回傳 false，
 * 並把狀態切回 STATE_PLAYING，讓遊戲繼續。
 */
bool story_next(Game *g)
{
    const LevelStory *story;
    int count;

    if (g == NULL || storyPhase == STORY_PHASE_NONE) {
        return false;
    }
    story = get_story(storyLevelId);
    if (story == NULL) {
        storyPhase = STORY_PHASE_NONE;
        return false;
    }

    count = current_phase_count(story);
    if (storyLineIndex + 1 < count) {
        storyLineIndex++;
        return true;
    }

    /* 最後一句：結束目前階段，回到遊戲 */
    storyPhase = STORY_PHASE_NONE;
    g->state   = STATE_PLAYING;
    return false;
}

/*
 * Boss 出場演出（做法 A）：
 * 由 logic.c 在每關「第一次生成 Boss 之前」呼叫，
 * 插入 Boss 名稱與出場台詞；播完後 logic 再繼續生成 Boss。
 * 尚未有任何關卡啟動劇情時呼叫，不做任何事。
 */
void story_boss_enter(Game *g)
{
    if (g == NULL || get_story(storyLevelId) == NULL) {
        return;
    }
    storyPhase    = STORY_PHASE_BOSS;
    storyLineIndex = 0;
    g->state      = STATE_STORY;
}

/* 取得目前這句的說話者；沒有劇情在播放或索引越界回傳 NULL（供 render.c 繪圖） */
const char *story_speaker(void)
{
    const LevelStory *story = get_story(storyLevelId);
    int count;

    if (story == NULL || storyPhase == STORY_PHASE_NONE) {
        return NULL;
    }
    count = current_phase_count(story);
    if (storyLineIndex < 0 || storyLineIndex >= count) {
        return NULL;
    }
    if (storyPhase == STORY_PHASE_INTRO) {
        return story->intro[storyLineIndex].speaker;
    }
    return story->bossIntro[storyLineIndex].speaker;
}

/* 取得目前這句的對話內容；沒有劇情在播放或索引越界回傳 NULL（供 render.c 繪圖） */
const char *story_text(void)
{
    const LevelStory *story = get_story(storyLevelId);
    int count;

    if (story == NULL || storyPhase == STORY_PHASE_NONE) {
        return NULL;
    }
    count = current_phase_count(story);
    if (storyLineIndex < 0 || storyLineIndex >= count) {
        return NULL;
    }
    if (storyPhase == STORY_PHASE_INTRO) {
        return story->intro[storyLineIndex].text;
    }
    return story->bossIntro[storyLineIndex].text;
}

/* 目前是否為 Boss 出場段落（供 render.c 套用 Boss 樣式） */
bool story_is_boss_phase(void)
{
    return storyPhase == STORY_PHASE_BOSS;
}

/* 目前關卡的 Boss 名稱；沒有進行中的關卡回傳 NULL */
const char *story_boss_name(void)
{
    const LevelStory *story = get_story(storyLevelId);

    if (story == NULL) {
        return NULL;
    }
    return story->bossName;
}

/* 目前播放進度：第幾句（0 起）；沒有劇情在播放回傳 -1 */
int story_line_index(void)
{
    if (storyPhase == STORY_PHASE_NONE) {
        return -1;
    }
    return storyLineIndex;
}

/* 目前階段的實際句數；沒有劇情在播放回傳 0 */
int story_line_count(void)
{
    return current_phase_count(get_story(storyLevelId));
}
