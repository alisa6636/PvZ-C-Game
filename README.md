# 植物大戰殭屍（C + SDL2）

小組作業：用 C 語言與 SDL2 函式庫製作植物大戰殭屍遊戲，共 **5 個關卡**，每關有最終 Boss。

## 📦 技術

- **語言**：C
- **圖形/音效**：SDL2（＋SDL2_ttf、SDL2_mixer）
- **開發環境**：Visual Studio 2022（或 VS Code）
- **版本控制**：Git + GitHub

## 🌿 分支分工

| 分支 | 負責人 | 內容 |
|---|---|---|
| `main` | 統合者 | 主線，只接受 Pull Request 合併 |
| `feature/objects` | 成員 A | 物件設計：`game.h`、植物/殭屍/投射物/陽光結構與定義 |
| `feature/logic` | 成員 B | 遊戲邏輯：主迴圈、碰撞、波次生成、5 關流程 |
| `feature/art-audio` | 成員 C | 美術與音效：SDL2 渲染、sprite、動畫、音效播放 |
| `feature/story` | 成員 D | 劇情：5 關劇情腳本、對話框、Boss 演出 |

**開發順序**：`objects`（最先定稿，是大家的基礎）→ `logic` 與 `art-audio` 並行 → `story` 最後。

## 🚀 新手開始（每位組員照做）

### 1. 裝工具

| 工具 | 下載 | 必要性 |
|---|---|---|
| Git | https://git-scm.com/downloads | 🔴 必裝 |
| Visual Studio 2022 Community（勾「使用 C++ 的桌面開發」） | https://visualstudio.microsoft.com/zh-hant/ | 🔴 必裝 |
| VS Code（選配，方便管理 git） | https://code.visualstudio.com/ | 🟡 建議 |
| SDL2 | 美術分支開始時再裝，見下方說明 | 🟡 之後 |

### 2. Clone 倉庫

打開 PowerShell（或 VS Code 終端機）：

```powershell
cd Documents
git clone https://github.com/alisa6636/PvZ-C-Game.git
cd PvZ-C-Game
```

### 3. 切到自己的分支

```powershell
git checkout feature/objects    # 成員 A
git checkout feature/logic      # 成員 B
git checkout feature/art-audio  # 成員 C
git checkout feature/story      # 成員 D
```

### 4. 第一次 push 自己的分支

```powershell
git push -u origin 自己的分支名
```

## 🔄 日常工作流程

```
開工 → git pull（更新）
     → 寫程式
     → git add .
     → git commit -m "說明這次改了什麼"
     → git push（上傳）
     → 功能完成 → 開 Pull Request → 統合者審查 → 合併進 main
```

### VS Code 圖形化操作（不用打指令）

1. VS Code 開啟 `PvZ-C-Game` 資料夾
2. 左側「原始檔控制」圖示（樹枝圖示）
3. **Pull**：左下角 `...` → 拉取（Pull），或點狀態列 🔄
4. **Commit**：檔案旁 `+` 加入暫存 → 輸入訊息 → 點 ✓ 提交
5. **Push**：左下角 `...` → 推送（Push），或點狀態列 ↑
6. **切分支**：點左下角分支名 → 選自己的分支

## 📏 協作規則

1. **只在自己分支 commit**，不要動別人的分支
2. **每天開工先 `git pull`**，拿別人最新修改
3. **commit 訊息要寫清楚**做了什麼（例：`完成向日葵生產陽光`）
4. **合併進 main 一律走 Pull Request**，由統合者審查
5. 衝突處理：**誰開 PR 誰解決**，處理完再請統合者合併

## 🎮 遊戲規格

- 棋盤：9 欄 × 5 列
- 5 個關卡，每關有最終 Boss
- 植物：向日葵（生產陽光）、豌豆射手（攻擊）、堅果（阻擋）、櫻桃炸彈（範圍爆炸）…
- 殭屍：一般、旗幟、Cone 頭、鐵桶、Boss
- 資源：陽光（种植物消耗）

## 📁 檔案結構（規劃）

```
PvZ-C-Game/
├── game.h        共用法標頭（結構、枚舉、函式宣告）
├── objects.c     物件定義（objects 分支）
├── logic.c       遊戲邏輯（logic 分支）
├── render.c      SDL2 渲染（art-audio 分支）
├── story.c       劇情（story 分支）
└── assets/       圖片、音效（art-audio 分支）
```

## 🔧 SDL2 安裝（美術分支開始前）

1. 下載 https://github.com/libsdl-org/SDL/releases 的 **SDL2-devel-VC.zip**
2. 解壓到 `C:\SDL2\`
3. Visual Studio 專案設定：
   - Include：`C:\SDL2\include`
   - Lib：`C:\SDL2\lib\x64`
   - 連結：`SDL2.lib`、`SDL2main.lib`
   - 把 `SDL2.dll` 複製到執行檔目錄
