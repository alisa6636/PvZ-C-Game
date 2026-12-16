# 專案指引（AGENTS.md）

> 這個檔案會被 OpenCode / AI 編程助手**自動讀取**。
> 任何組員 clone 倉庫後，自己的 OpenCode 都會載入這裡的內容，立刻進入狀況。
> 有新的約定、進度、注意事項，**請直接更新這個檔並 commit**，全組共享。

---

## 1. 專案目標

用 **C 語言 + SDL2** 做一個「植物大戰殭屍」（Plants vs. Zombies）遊戲。

- **5 個關卡**，每關最後有一只 **Boss**。
- 圖形/音效：SDL2（搭配 SDL2_ttf、SDL2_mixer）。
- 整合開發環境：Visual Studio 2022（或更新版）。
- 程式語言：**純 C**（C99 或更高）。

## 2. 倉庫與分支

- GitHub 倉庫：`https://github.com/alisa6636/PvZ-C-Game`
- 主分支：`main`（**只接受 Pull Request 合併**，不直接 push）。
- 四個功能分支（一人一條，**開工先切到自己的分支**）：

| 分支 | 負責內容 | 主要檔案 |
|---|---|---|
| `feature/objects` | 物件設計：植物/殭屍/投射物/陽光的資料與初始化 | `objects.c` |
| `feature/logic` | 遊戲邏輯：主迴圈、碰撞、波次、5 關流程 | `logic.c` |
| `feature/art-audio` | 美術與音效：SDL2 渲染、圖片、聲音 | `render.c`、`audio.c` |
| `feature/story` | 劇情：故事腳本、對話、關卡名稱 | `story.c` |

**共用檔案**：`game.h`（所有結構與函式宣告的「設計圖」）。改 `game.h` 要特別小心，因為全組都依賴它——改動前先在分支上討論。

## 3. 開發順序

1. **objects** 先做（其他分支的地基）。
2. **logic** 與 **art-audio** 可平行開發。
3. **story** 最後做（需要前面的系統都定位後）。

## 4. 編譯與測試

### 純 C 邏輯測試（不需要 SDL2）

`logic.c` 和 `test_logic.c` 是純 C，不依賴 SDL2，可直接編譯驗證。

在「**x64 Native Tools Command Prompt for VS**」裡：

```bat
cl /utf-8 /W3 test_logic.c logic.c /Fe:test_logic.exe
test_logic.exe
```

> 一定要加 `/utf-8`，否則中文註解會報編碼警告。

### 需要 SDL2 的部分（art-audio 分支）

`game.h` 用 `USE_SDL` 巨集隔開 SDL 依賴：
- **沒有**定義 `USE_SDL` 時：純 C 可編譯（logic / objects / story 分支）。
- **定義** `USE_SDL` 時：才引入 `<SDL2/SDL.h>`（art-audio 分支）。

所以寫邏輯/物件/劇情時，**不要**直接 `#include <SDL2/SDL.h>`，保持純 C 可獨立編譯。

## 5. 程式碼約定

- 檔名、函式、變數用**英文小寫 + 底線**（如 `update_playing`、`zombieBudget`）。
- 結構體欄位用**駝峰式**（如 `maxHp`、`armorHp`）。
- 列舉值用**全大寫 + 底線**（如 `STATE_PLAYING`、`PLANT_SUNFLOWER`）。
- 每個函式前寫**簡短註解**說明用途。
- Magic number（魔法數字）盡量用 `game.h` 的常數（如 `ROWS`、`COLS`、`CELL_W`）。
- 指標要檢查 `NULL`；陣列索引不要越界。

## 6. 協作規則（重要）

1. **開工**：先 `git checkout 自己的分支` → `git pull`。
2. **寫程式**：只改自己分支的檔案；要動 `game.h` 或別人分支的檔案，先討論。
3. **提交**：`git add .` → `git commit -m "簡短說明"` → `git push`。
4. **完成一個功能**：開 **Pull Request** 合併進 `main`，由統合者審查。
5. **衝突處理**：誰開 PR 誰負責解決衝突。
6. **commit 訊息**：用「動詞開頭、講清楚做了什麼」，例如
   `feat(logic): 新增櫻桃炸彈爆炸邏輯`、`fix(art): 修正殭屍圖片偏移`。

## 7. 目前進度（2026-12）

- ✅ `game.h` v1：棋盤/植物/殭屍/投射物/陽光/關卡 結構定義。
  - ⚠️ v1.1（`feature/game-balance`）：`Level.unlockable` 由 `[3]` 擴充為 `[4]`，1–5 關全部開放四種植物（向日葵/豌豆/堅果/櫻桃炸彈）。目前 `unlockable` 尚未在种植邏輯中強制檢查，之後新增植物再擴充並考慮是否實作關卡限制。
  - ⚠️ v1.2（`feature/game-balance`）：`Level` 新增 `ZombieType enemies[5]` + `int enemyCount`（本關出現的敵人種類，第 1～5 關依序 1～5 種，Boss 算在其中），並保留 `bossType`。`objects.c` 的 `levelTable` 與 `logic.c` 的波次/Boss 生成改讀這兩個欄位，取代寫死的關卡規則。
  - ⚠️ v1.3（`feature/game-balance`）：`MAX_PLANTS` 30→50（棋盤 9 欄 × 5 列 = 45 格，30 個槽位不夠會造成右三欄種不下去的 bug）；`Game` 新增 `bool shovelMode`（鏟子模式）；新增 `remove_plant()` 宣告。
- ✅ `feature/game-balance`（整合分支）：已把隊友近期變整合併進 `feature/game-balance` 並通過全部測試——
  - **Fayecat01 `origin/feature/objects`**：採用 `enemies[]`/`enemyCount`/`bossType` 關卡結構（見 game.h v1.2）。
  - **Daisy `origin/feature/art-audio-assets`**：平衡調整——向日葵產陽間隔 450→480 幀、天上掉陽光 540→480 幀、陽光存在時間 600→750 幀；殭屍預算下調（10/15/20/25/30 → 6/9/12/15/18）、生成間隔拉長（300/250/200/150/120 → 360/300/260/220/180）。
  - **初始陽光改回 150**：Daisy 曾把初始陽光 150→100，後經討論改回 150（起步較寬裕），`objects.c` 的 `game_init`/`load_level` 兩處皆為 150。
  - **保留我方數值**：`unlockable[4]`（四種植物全關卡開放）、Boss 血量 400/600/800/1000/1500。
  - **關卡敵人 progression**（對齊 story 分支）：L1 一般+旗幟｜L2 一般+鐵桶｜L3 +Cone｜L4 +鐵桶｜L5 全部；Boss 依關別為 旗幟/鐵桶/Cone/旗幟/殭屍王。
  - **選敵改為「依進度遞進」**（`logic.c`）：`enemies[]` 由弱到強排列，波次生成時不再「輪流」挑敵人，而是依「已生成進度」映射到陣列索引——前期出前面的弱敵人、後期才遞進到後面的強敵人。第 1 關因此變成「前幾波一般殭屍、最後才來旗幟」（原本整關都是旗幟）。`test_logic.c` 已補「前段是一般、後段才旗幟」斷言，全數通過。
  - `test_logic.c` 波次/Boss/敵人種類斷言已同步更新，47+ 項全數通過。
- ✅ **殭屍速度統一放慢**（`feature/game-balance`）：`logic.c` 新增 `ZOMBIE_SPEED_SCALE 0.75` 常數，`spawn_zombie` 設完速度後對**所有**殭屍（含 Boss）統一乘上此倍率（全部慢 25%），相對比例（旗幟比一般快、Boss 最慢）不變。日後要調整手感只改這一個數。
- ✅ **右三欄種植物 bug 修正＋鏟子功能**（`feature/game-balance`）：
  - **Bug 根因**：`MAX_PLANTS=30` 小於棋盤 45 格（9 欄 × 5 列），種滿 30 株後右邊三欄（col 6–8）會無聲失敗。修正：`game.h` 的 `MAX_PLANTS` 30→50；`place_plant` 找不到槽位時補上「No space left to plant!」提示。
  - **鏟子**：右側面板種子框下方新增鏟子按鈕（`render.c` 繪製、`main.c` 點判，位置常數兩檔一致）。點按鈕開啟鏟子模式（黃框高亮、與選植物互斥），再點棋盤上的植物即挖除；`logic.c` 新增 `remove_plant()`（挖除後槽位釋放、**陽光不退**，照原版規則）；右鍵或點種子包可取消鏟子模式；CONTROLS 提示框加了「Shovel Dig」一行。
  - `test_logic.c` 補兩項測試：45 格全可種（回歸測試）、鏟子挖除不退陽光＋同格可補種。全數通過。
- ✅ **櫻桃炸彈爆炸範圍改 3×3 九宮格**（`feature/game-balance`）：
  - 原本十字範圍（櫻桃格＋上下左右，**排除對角**，共 5 格）改為完整 **3×3 九宮格**（櫻桃格＋周圍八格，**含對角**，共 9 格）。`logic.c` 拿掉排除對角的 `cross` 判定，只留 3×3 的 `near` 檢查。
  - 傷害不變：範圍內所有殭屍吃 **400 點**（先扣防具、再扣本體血）。炸後櫻桃消失、槽位釋放。
  - `test_logic.c` 新增「對角格殭屍也被炸死」的回歸測試。全數通過。
- ✅ `feature/logic`：核心邏輯完成並通過測試——
  - 植物系統（種植、扣陽光、冷卻）
  - 殭屍系統（生成、移動、啃食）
  - 戰鬥（豌豆飛行、碰撞、扣血、防具）
  - 波次生成、Boss 出現、5 關流程
  - 櫻桃炸彈 3x3 爆炸、`next_level` 關卡推進、全破狀態
- ✅ `feature/objects`：完成並通過測試（`objects.c`）——
  - 植物資料表（4 種：血量、行動冷卻、陽光造價）
  - 殭屍資料表（5 種：血量、防具、速度、啃食傷害）
  - 5 關關卡設定（殭屍預算、生成間隔、Boss 血量、可用植物）
  - `game_init` / `load_level` / `plant_name` / `zombie_name`
  - 新增 `plant_template` / `zombie_template` 查詢函式（`game.h` 已同步宣告，供 logic / art-audio 取用物件屬性）
  - ⚠️ 整合注意：`feature/logic` 的 `logic.c` 內有**暫時的** `game_init` / `load_level` / `plant_name` / `zombie_name` 實作，合併時須刪除，改用 `objects.c` 的版本
- ⏳ `feature/art-audio`：待開始（需先裝 SDL2）。
- ⏳ `feature/story`：等待劇情腳本。

## 8. 給 AI 助手（OpenCode）的提示

- 回答請用**繁體中文（台灣用語）**。
- 使用者是**初學者**，請給**逐步、清楚**的說明，不要只丟程式碼。
- 改程式前先看 `game.h` 的現有結構，**沿用**既有的命名與風格。
- 每次完成一個小功能，**主動建議 commit + push**。
- 不確定需求時**先問**，不要擅自大改。
