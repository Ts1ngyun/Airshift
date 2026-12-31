<div align="center">

# 掠空 AIRSHIFT

**想把剛剛沒躲掉的那一發，再飛一遍。**

[**下載 Mac 原生試飛版 0.2.16**](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)　·　[**地圖與塗裝工坊**](workshop/README.md)　·　[**原生版操作**](native/Play-0216.txt)　·　[**原生版原始碼**](native/README.md)

</div>

## 原生試飛版 0.2.16

選一架飛機，把來襲調成只有毒刺，試一次轉彎。回機庫按 O 看回放，下一輪換個時機交熱誘。也可以換到防空車裡，從對手的角度看這個動作。

| 下載 | 內容 |
|---|---|
| [Mac 原生版 · 299 MB](https://github.com/Ts1ngyun/Airshift/releases/download/native-0.2.16/Airshift-0.2.16-Mac-AppleSilicon.zip) | Apple 晶片，macOS 14 以上。內含霜灣群島，可離線遊玩。採本機臨時簽章，未經 Apple 公證。 |
| [攀升 · 207 MB](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-Iceland-0.2.15.zip) | 自訂訓練、摘車練習。 |
| [航天基地 · 547 MB](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-SpaceCenter-0.2.15.zip) | 自訂訓練、分散配置的「全都是毒刺」。 |

解壓縮本體後，在機庫按 **G** 進入創意工坊。瀏覽、下載地圖和塗裝無須登入 GitHub。已有地圖 ZIP 可以直接拖進機庫或按 **I** 匯入。安裝後才會在支援的模式顯示地圖。**下載前請閱讀[使用須知及免責聲明](DISCLAIMER.md)與[素材來源](NOTICE.md)。** 工坊作品由各提交者負責。作者與維護者在法律允許的最大範圍內免責，依法不能排除的責任不受影響。

新機庫保留了即時 3D 模型。進入「训练设置」，頂部可以切換原版「简体中文」與「极其猫中文」。到「音画」先看例句，按「应用并返回」記住選擇。語言只影響介面文字，按鍵、語音和飛行數值不變。詳見[原生版說明](native/README.md)與[工坊操作](native/Tools/Workshop/README.md)。

![0.2.16 的狗鬥機庫](native/screens/hangar.png)

自有程式碼採 MIT 授權。作者有權授權的原創調校資料和練習部署採[非商業資源授權](LICENSES/Airshift-NC.md)。來自《三角洲行動》的模型、貼圖、音效和原始資料歸原權利人所有。模擬器的飛行及導引邏輯包含自行實作與估算的部分。這是獨立練習專案，未獲官方背書。涉及權利問題請[聯絡維護者](https://github.com/Ts1ngyun/Airshift/issues/new?template=rights.md)，核實後會採取相應措施。

---

## 網頁與 Electron 版 v2.1.3

以下保留原有跨平台版本的下載、畫面、操作與建置步驟。此系列版本號獨立。Windows 使用者仍可下載既有版本。0.2.16 的原生功能尚未提供 Windows 版。

<div align="center">

**可完全離線遊玩的低空飛行練習與防空規避模擬器**

[![Version](https://img.shields.io/badge/版本-v2.1.3-10b981?style=flat-square)](https://github.com/Ts1ngyun/Airshift/releases/tag/v2.1.3)
[![Platform](https://img.shields.io/badge/平台-Windows%20x64%20%7C%20macOS%20arm64%20%7C%20離線網頁-2563eb?style=flat-square)](#下載與開始遊玩)
[![Engine](https://img.shields.io/badge/技術棧-Three.js%20r187%20%C2%B7%20Electron%2045.7-111827?style=flat-square)](package.json)
[![Offline](https://img.shields.io/badge/執行模式-100%25%20本機離線-16a34a?style=flat-square)](#下載與開始遊玩)
[![License: MIT](https://img.shields.io/badge/程式碼授權-MIT-f59e0b?style=flat-square)](LICENSE)

[下載與遊玩](#下載與開始遊玩) · [畫面預覽](#畫面預覽) · [核心特色](#核心特色) · [基本操作](#基本操作速查) · [開發與打包](#開發與打包) · [版本演進](#版本演進摘要) · [文件與授權](#文件導覽)

</div>

> [!IMPORTANT]
> 本專案由玩家獨立開發（[@Ts1ngyun](https://github.com/Ts1ngyun)），僅供個人離線娛樂與非商業飛行練習，**並非任何商業遊戲之官方產品**。首次啟動前須閱讀並確認[遊玩須知與免責聲明](DISCLAIMER.md)；自有程式碼採 [MIT 授權](LICENSE)，模型、貼圖、音效與第三方資料之權利獨立處理，轉發整包或使用素材前請務必詳閱[素材與第三方聲明](NOTICE.md)。

---

## 專案簡介

**掠空 AIRSHIFT** 是一款以 **Three.js** 打造的離線低空飛行練習工具，提供 **Windows / macOS 桌面獨立版（內建 Electron）** 與 **單檔離線網頁版（`Airshift.html`）**。

內建 **4 種機型**、**2 張低空地形地圖**、**33 課 199 步結構化飛行教學**、**9 類來襲防空規避**、**雙機狗鬥**與**錄影對照校準**。所有模型、場景、音效與練習曲線皆已內嵌，無須安裝 Node.js 亦無須連線即可暢玩。

---

## 下載與開始遊玩

前往 [**v2.1.3 雙端發行頁面**](https://github.com/Ts1ngyun/Airshift/releases/tag/v2.1.3) 下載對應版本：

| 平台 | 下載套件 | 啟動方式 |
| --- | --- | --- |
| **Windows 10 / 11 x64** | [Airshift-v2.1.3-Windows-x64.zip](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-Windows-x64.zip) | 完整解壓縮並保留同目錄內所有檔案，雙擊 `Airshift.exe` |
| **macOS Apple Silicon** | [Airshift-v2.1.3-macOS-arm64.zip](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-macOS-arm64.zip) | 解壓縮後開啟 `Airshift.app` |
| **單檔離線瀏覽器版** | [Airshift.html](Airshift.html) | 直接以開啟硬體加速的 Edge 或 Chrome 開啟即可遊玩 |

> [!NOTE]
> - **離線與存檔**：桌面版與瀏覽器版均無須 Node.js，設定、鍵位與練習紀錄各自保存於本機，互不干擾。桌面版獨立處理滑鼠事件，可避免瀏覽器右鍵滑動手勢干擾。
> - **簽章與校驗**：macOS 版採本機臨時簽章（未經 Apple 公證），Windows 版未附發行者簽章；執行前請核實來源並比對壓縮檔的 SHA-256 校驗值。
> - **畫質提示**：新存檔預設採低畫質以兼顧流暢度；首次切換至精緻畫質時，著色器編譯可能需要短暫等待。

---

## 畫面預覽

<table>
  <tr>
    <td width="50%" align="center">
      <img src="previews/f35-hangar-210.jpg" alt="訓練大廳與 F-45A 機庫" />
      <br /><sub><b>訓練大廳與 3D 機庫</b>（支援旋轉縮放與四機型即時切換）</sub>
    </td>
    <td width="50%" align="center">
      <img src="previews/attack-seat-213.jpg" alt="突擊直升機 3D 駕駛艙" />
      <br /><sub><b>突擊直升機 3D 座艙與即時儀表</b>（v2.1.3）</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="previews/warning-213.jpg" alt="運輸直升機座艙與飛彈來襲告警" />
      <br /><sub><b>運輸直升機座艙與來襲方向告警</b>（v2.1.3）</sub>
    </td>
    <td width="50%" align="center">
      <img src="previews/school206.jpg" alt="飛行教學與雙機實操航跡" />
      <br /><sub><b>飛行教學與雙機實操航跡圖解</b>（33 課 199 步）</sub>
    </td>
  </tr>
</table>

---

## v2.1.3 重點更新

- **四機型 3D 座艙全面補齊**：按 `C` 切換進艙。突擊直升機新增 3D 駕駛艙與即時雙層儀表、固定翼更新艙內螢幕與 HUD 圖集，運輸直升機與偵察直升機補齊艙內表面細節。
- **駕駛位原聲告警**：內建駕駛位原聲與備用原聲，可於「視聽 → 警報與音效」隨時試聽、切回舊版錄音，或載入本機音訊暫時替換。
- **預設鍵位更新與舊檔相容**：新存檔預設採用 **「預設鍵位 · PC」**（左 `Shift` 抬頭、左 `Ctrl` 壓頭、`Space` 加力）；既有存檔與 **「作者預設 · Kiana」**（滑鼠側鍵俯仰）完整保留。
- 完整轉換清單與模擬邊界請參閱 [2.1.3 雙端更新說明](2.1.3-双端更新.md)。

---

## 核心特色

### 四大機型與三維座艙
支援即時切換機型與獨立保存手感倍率、鍵位、自動調平與視角回正開關：

| 機型 | 定位與特色 | 專屬教學 |
| --- | --- | ---: |
| **偵察直升機（小鳥）** | 輕巧靈活、低空穿插與精細微調，支援近地隱匿 | 5 課 |
| **突擊直升機（武直）** | 反載具火箭、線控飛彈（1000 m 行程即時顯示）與空空飛彈，配備 3D 駕駛艙與雙層儀表 | 3 課 |
| **運輸直升機（魚鷹／運直）** | 垂直起降與平飛模式切換（`Z` 鍵），重視慣性控制與座艙觀察 | 4 課 |
| **固定翼戰鬥機（F-45A）** | 平飛 350 km/h、加力 450 km/h，支援垂直懸停、獨立 3D 座艙、可動噴口與空戰機動 | 21 課 |

### 多元訓練模式
- **自訂訓練**：整合打靶、規避與綜合練習，9 類來襲武器、地面車輛、AA 30 mm 機砲與雷射標定共 12 項可自由勾選；另附「高威脅目標」計時觸發機制。
- **狗鬥模式**：與 AI 對手從地圖兩端相向入場，可指定或輪換對手機型，支援空空配裝與擊落換機。
- **系統化飛行教學（33 課／199 步）**：涵蓋懸停、俯仰制動、垂直回環、單／雙環、切圈、高低悠悠等機動；支援 0.5x–1x 示範慢放、逐步暫停、單步重練、實操航跡對照、雙機實操與六段聽音辨識測驗。
- **錄影對照與跟飛校準**：提供 13 組跨機型錄影曲線對照與座艙跟飛模式，完成後可檢視三軸輸入復盤；另有動態數據面板檢視即時轉速、姿態與航跡。

### 地形、補給與告警系統
- **兩張低空訓練地圖**：預設「**海崖礦區**」（串聯西岸碼頭、山腰公路、礦區、輸送廊與東部機場）與「**雲脊峽谷**」（2.4 × 3 km 河谷、斜拉橋、跑道與燈塔），兩圖皆配置 4 處共用 30 秒冷卻的空中補給點。
- **四階段防空告警與反制**：依序區分**雷射鎖定（內圈黃弧）**、**飛彈預鎖（外圈黃弧）**、**鎖定完成（紅弧實點）**與**飛彈來襲（加粗紅弧與警示圖示）**；搭配熱誘干擾（`X`）、快速修復（`G`）、地形遮蔽斷鎖與 30 公尺近地隱匿。
- **高度客製化**：內建三套鍵鼠預設、鍵鼠協同、可選遊戲手把支援、`Esc` 局內即時調整彈道與動力參數；外觀可切換「三角洲載具模型」、自建低／高面，或匯入本機靜態 `.glb` 模型。

---

## 基本操作速查

以下為 v2.1.3 新存檔預設的 **「預設鍵位 · PC」** 佈局；可於大廳「操控設定 → 鍵盤＆滑鼠」自由修改，或切換為 **「作者預設 · Kiana」**（滑鼠 4/5 側鍵控制俯仰）與 **「Windows 主映射 · 02」**。

| 操作項目 | 預設按鍵 | 補充說明 |
| --- | --- | --- |
| **升力／加減速** | `W` / `S` | 旋翼機控制升降，固定翼控制油門 |
| **偏航（左右轉向）** | `A` / `D` | 搭配滑鼠左右微調偏航（可於設定改為橫滾） |
| **橫滾（左右傾側）** | `Q` / `E` | — |
| **俯仰（抬頭／壓頭）** | 左 `Shift` / 左 `Ctrl` | 亦支援滑鼠上下微調與方向鍵 `↓` / `↑` |
| **加力（固定翼）** | `Space` | 右 `Shift` 備用；連續 5 秒過熱、冷卻 4 秒 |
| **切換飛行模式** | `Z` | 運輸直升機與固定翼切換垂直／平飛模式 |
| **座艙／越肩視角** | `C` / 滑鼠右鍵 | 固定翼右鍵切換越肩，其餘機型右鍵進艙；艙內右鍵放大 |
| **後視／座艙觀察** | 按住 `V` | 固定翼與運輸直升機艙內可獨立轉頭觀察，放開回正 |
| **熱誘／快修** | `X` / `G` | 熱誘立即清除告警並提供短暫免鎖；快修回復機體耐久 |
| **手動標記／全圖** | 滑鼠中鍵（或 `T`） / 按住 `M` | 標記顯示血量與三維距離 10 秒；按住 `M` 檢視全圖航跡 |
| **機身調平／暫停／指南** | `Alt` / `Esc`（或 `P`） / `H` | `Esc` 局內可即時微調手感、FOV 與彈道參數 |

---

## 開發與打包

環境需求：**Node.js 24**（首次安裝相依套件需連線；一般遊玩無須安裝 Node.js）。

### 本機建置與開發預覽

```sh
# 安裝相依套件、執行單元測試並建置 airshift.js 與離線版 Airshift.html
npm ci
npm test
npm run build

# 開啟離線單檔預覽（Windows 可直接雙擊 Airshift.html）
open Airshift.html
```

開發時若需即時自動編譯並透過本機伺服器預覽 `index.html`：

```sh
./node_modules/.bin/esbuild src/entry.js --bundle --loader:=text --loader:.md=text --outfile=airshift.js --servedir=. --serve=127.0.0.1:8000
```

### 封裝桌面版（Electron 45.7.0）

<details>
<summary><b>封裝 Windows x64 便攜包</b></summary>

準備 Python 3 與 [Electron 45.7.0 Windows 官方執行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-win32-x64.zip) 並放入 `.work/` 目錄：

```sh
npm run build
python3 desktop/package_windows.py .work/electron-v45.7.0-win32-x64.zip ../Airshift-v2.1.3-Windows-x64.zip
```

</details>

<details>
<summary><b>封裝 macOS Apple Silicon 應用程式</b></summary>

在 Apple Silicon Mac 上準備 [Electron 45.7.0 macOS 官方執行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-darwin-arm64.zip) 並放入 `.work/` 目錄：

```sh
bash desktop/package_mac.sh .work/electron-v45.7.0-darwin-arm64.zip ../Airshift.app
codesign --verify --deep --strict ../Airshift.app
ditto -c -k --sequesterRsrc --keepParent ../Airshift.app ../Airshift-v2.1.3-macOS-arm64.zip
```

</details>

### 程式碼模組導覽

<details>
<summary><b>檢視主要模組與檔案對應表</b></summary>

| 功能區塊 | 主要檔案 |
| --- | --- |
| 機型限高、配裝數值與來源標記 | `src/tuning.js`、`src/magazine.js` |
| 飛行物理、狀態、視角與計分 | `src/flight.js`、`src/jet-motion.js`、`src/rotor64.js`、`src/course-length.js`、`src/scoring.js` |
| 狗鬥、地形、手感與本機外觀 | `src/duel.js`、`src/region.js`、`src/feel.js`、`src/local-model.js` |
| 來襲動畫、判定、告警與音效 | `src/arcade.js`、`src/alert-state.js`、`src/alert-hud.js`、`src/warning-ring.js`、`src/audio.js`、`src/alert-clips.js` |
| 機載／來襲模型與視覺特效 | `src/projectile-models.js`、`src/trail-styles.js`、`src/flight-fx.js`、`src/vapour.js`、`src/contact-fx.js` |
| 空中巡邏、補給點與地面單位 | `src/air-patrol.js`、`src/supply.js`、`src/stage.js`、`src/patrol.js`、`src/source-models.js`、`src/units.js` |
| 兩張地圖、渲染與儀表小地圖 | `src/coast.js`、`src/coast-scene.js`、`src/valley.js`、`src/world.js`、`src/airframes.js`、`src/chart.js`、`src/instruments.js`、`src/hud.js` |
| 飛行教學、分步實操與鍵顯 | `src/school.js`、`src/syllabus.js`、`src/lesson.js`、`src/key-display.js` |
| 錄影對照、跟飛、復盤與校準 | `assets/motion/`、`src/flight-comparison.js`、`src/compare-panel.js`、`src/follow.js`、`src/capture.js`、`src/fit.js` |
| 大廳、配裝、存檔、鍵位與設定 | `index.html`、`style.css`、`src/main.js`、`src/hangar.js`、`src/loadout.js`、`src/bindings.js`、`src/settings.js` |
| 桌面端殼層與封裝腳本 | `desktop/main.cjs`、`desktop/package_mac.sh`、`desktop/package_windows.py` |

</details>

### 驗證與自動化測試

- **檔案完整性校驗**：於專案根目錄執行 `shasum -a 256 -c SHA256SUMS.txt`（發行頁同名檔僅校驗 Windows ZIP）。
- **數值與錄影對照**：執行 `npm run measure` 驗證歷史標註、四機型模擬值與回放曲線；單獨複查固定翼懸停與其他錄影可執行 `node qa/hover-reference.mjs` 與 `node qa/capture-reference.mjs`。
- **Playwright 介面測試（選用）**：
  ```sh
  npm install --prefix .work --no-save playwright@1.66.0
  export NODE_PATH="$PWD/.work/node_modules" CHANNEL=msedge
  node qa/notice-layout.cjs && node qa/desktop214.cjs && node qa/quick-tune.cjs
  ```
- **Windows 發行流程檢查**：詳見 [.github/workflows/windows-player.yml](.github/workflows/windows-player.yml)（核對 `desktop/windows.sha256` 並自動化驗證啟動、首次須知、WebGL 起飛與座艙切換）。
- 模型與貼圖皆已預先烘焙至倉庫，一般建置無須原始素材目錄；若需重新匯入外觀，請參閱[匯入工具說明](tools/README.md)。

---

## 版本演進摘要

<details>
<summary><b>展開檢視 v2.1.2 至 v6.3.0 主要更新歷程</b></summary>

- **2.1.2 · 駕駛位與訓練規則**：偵察與運輸直升機新增 3D 座艙、固定翼補齊表面細節，接入新視角、瞄具、鎖定提示、受擊震動與傷害資料（可於設定切回 2.1.1 對照）。詳見[2.1.2 資料合併](2.1.2-资料合并.md)。
- **2.1.0 · 配置表與固定翼 3D 座艙**：預設啟用配置表（含 23 條武器紀錄與 13 條旋翼曲線）；固定翼新模型新增獨立座艙與可動噴口。詳見[2.1.0 數據對照](2.1.0-数据对照.md)。
- **2.0.16 · 旋翼動力試飛**：旋翼機接入第 64 批 106 條曲線與模擬轉速顯示，強化放鍵慣性、反打與微調手感。
- **2.0.15 · F-45A 巡航動力**：接入第 16 批 49 條空中巡航藍圖曲線與 29 條鏡頭曲線，支援發動機轉速模擬與速度上限分檔。
- **2.0.11 – 2.0.7 · 操控與視角優化**：加入鍵鼠協同、可選遊戲手把（三種佈局）、旋翼 ±15° 俯仰升力、固定翼垂直懸停偏航、線控 1000 m 實際行程計數、視角自動回正與機身自動調平獨立開關。
- **2.0.6 – 2.0.5 · 地圖、教學與對照系統**：新增「海崖礦區」地圖、四處空中補給站、33 課 199 步飛行教學（含雙機實操與聽音練習）以及 13 組錄影對照跟飛。
- **v6.3.0（歷史版本）**：[Windows x64 試玩包](https://github.com/Ts1ngyun/Airshift/releases/download/v6.3.0/Airshift-v6.3-Windows-x64.zip) · [歷史發行頁面](https://github.com/Ts1ngyun/Airshift/releases/tag/v6.3.0)。

</details>

---

## 文件導覽

- **操作與現況**：[完整操作指南](HANDOFF.md) · [2.1.3 雙端更新說明](2.1.3-双端更新.md) · [已知限制](BLOCKERS.md) · [驗證紀錄](TEST_REPORT.md)
- **資料與校準**：[2.1.2 資料合併](2.1.2-资料合并.md) · [2.1.0 數據對照](2.1.0-数据对照.md) · [2.0.6 錄影對照報告](录屏对照-2.0.6.md) · [B 站飛行教學對照](B站飞行教学对照.md) · [手感校準建議](手感校准建议.md) · [數據與靶標](数据与靶标.md) · [來襲練習與版本對照](来袭练习与版本对照.md) · [實測錄影清單](实测录屏清单.md)
- **音效與工具**：[音效與錄音說明](assets/audio/README.md) · [素材匯入工具說明](tools/README.md)

---

## 授權與免責聲明

- **自有程式碼與開發文件**：採 [MIT 授權條款](LICENSE)，保留著作權與授權聲明即可自由使用、修改與分發。
- **第三方素材與媒體**：模型、貼圖、遊戲錄音、結算配圖、商標及第三方資料均歸各自權利人所有，MIT 授權**不包含**上述素材之轉授權；詳見 [素材與第三方聲明](NOTICE.md)。
- **免責與安全提醒**：本軟體按「現狀」提供，畫面包含閃光、快速翻轉與爆炸聲效，請適度調整音量並注意遊玩安全；完整條款請閱讀 [遊玩須知與免責聲明](DISCLAIMER.md)。
