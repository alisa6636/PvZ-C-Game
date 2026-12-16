# 植物大戰殭屍（C + SDL2）

小組作業：用 C 語言與 SDL2 函式庫製作植物大戰殭屍遊戲，共 **5 個關卡**，每關有最終 Boss。

## 📦 技術

- **語言**：C（C99）
- **圖形/音效**：SDL2（＋SDL2_image、SDL2_mixer、SDL2_ttf）
- **開發環境**：Visual Studio 2022（或更新版）
- **版本控制**：Git + GitHub

## 🌿 分支分工

| 分支 | 負責人 | 內容 |
|---|---|---|
| `main` | alisa6636（統合者） | 主線，只接受 Pull Request 合併 |
| `feature/objects` | Fayecat01 | 物件設計：`game.h`、植物/殭屍/投射物/陽光結構與定義 |
| `feature/logic` | alisa6636 | 遊戲邏輯：主迴圈、碰撞、波次生成、5 關流程 |
| `feature/art-audio-assets` | Daisy | 美術與音效：SDL2 渲染、sprite、動畫、音效播放 |
| `feature/story` | 林芸萱（Lin Yun Hsuan） | 劇情：5 關劇情腳本、對話框、Boss 演出 |
| `feature/game-balance` | alisa6636 | 整合分支：合併各分支、難度平衡、UI 修正 |

## 🔨 建置與執行

### 需求

- Visual Studio 2022+（安裝時勾「使用 C++ 的桌面開發」）
- SDL2 四個函式庫（VC 版本，安裝方式見下方「SDL2 安裝」）

### 快速建置（推薦）

專案根目錄有 `build.bat`，會自動偵測 Visual Studio 與 SDL2 路徑：

```powershell
# 建置遊戲（需要 SDL2）
.\build.bat

# 只跑邏輯測試（純 C，不需要 SDL2）
.\build.bat test
```

建置成功後執行：

```powershell
.\pvz_game.exe
```

`build.bat` 會自動把 4 個 SDL2 DLL 複製到 exe 旁邊，遊戲可直接執行。

### SDL2 路徑設定

`build.bat` 預設在 `C:\SDL2` 尋找 SDL2。如果你的 SDL2 裝在別處，設定環境變數：

```powershell
$env:SDL2_ROOT = "D:\MySDL2"   # 指向 SDL2 根資料夾
.\build.bat
```

## 🔧 SDL2 安裝

遊戲模式需要 **4 個 SDL2 函式庫**：

| 函式庫 | 用途 |
|---|---|
| SDL2 | 核心（視窗、輸入、計時） |
| SDL2_image | 載入 PNG/JPG 圖片 |
| SDL2_mixer | 播放音效與音樂 |
| SDL2_ttf | 文字渲染 |

### 安裝步驟

1. 下載 4 個 ZIP（VC 版本）：
   - [SDL2-devel-VC.zip](https://github.com/libsdl-org/SDL/releases)
   - [SDL2_image-devel-VC.zip](https://github.com/libsdl-org/SDL_image/releases)
   - [SDL2_mixer-devel-VC.zip](https://github.com/libsdl-org/SDL_mixer/releases)
   - [SDL2_ttf-devel-VC.zip](https://github.com/libsdl-org/SDL_ttf/releases)

2. 全部解壓到 `C:\SDL2\`，資料夾結構如下：

```
C:\SDL2\
├── SDL2-2.32.10\
│   ├── include\        （SDL.h 等標頭檔，扁平結構）
│   └── lib\x64\
├── SDL2_image-2.8.2\
│   ├── include\
│   └── lib\x64\
├── SDL2_mixer-2.8.2\
│   ├── include\
│   └── lib\x64\
└── SDL2_ttf-2.22.0\
    ├── include\
    └── lib\x64\
```

> **注意**：VC 壓縮包的 `include\` 是扁平結構（`SDL.h` 直接在 `include\` 下，沒有 `SDL2` 子資料夾），而原始碼使用 `<SDL2/SDL.h>` 寫法——`build.bat` 會自動把所有標頭檔整合成正確結構，不需手動處理。

> 如果解壓後出現巢狀同名資料夾（如 `SDL2_ttf-2.22.0\SDL2_ttf-2.22.0\`），`build.bat` 會自動偵測正確路徑，不影響建置。

## 🎮 遊戲規格

- 棋盤：9 欄 × 5 列
- 5 個關卡，每關有最終 Boss
- 植物：向日葵（生產陽光）、豌豆射手（攻擊）、堅果（阻擋）、櫻桃炸彈（3×3 範圍爆炸）
- 殭屍：一般、旗幟、Cone 頭、鐵桶、Boss（各關不同）
- 資源：陽光（种植物消耗）
- 鏟子：可挖除已種植的植物（不退陽光）

## 📁 檔案結構

```
PvZ-C-Game/
├── game.h           共用法標頭（結構、枚舉、函式宣告）
├── objects.c        物件定義（植物/殭屍/關卡資料表）
├── logic.c          遊戲邏輯（主迴圈、碰撞、波次、關卡流程）
├── render.c         SDL2 渲染（繪製棋盤、植物、殭屍、UI）
├── audio.c          SDL2 音效（播放、音量控制）
├── story.c          劇情（對話、關卡介紹）
├── main.c           程式進入點
├── test_logic.c     邏輯單元測試
├── build.bat        可攜式建置腳本
├── assets/          圖片、音效（45 個檔案）
└── README.md        本文件
```