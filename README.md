<div align="center">

# 掠空 AIRSHIFT

**刚才那发毒刺没躲开？再飞一遍。**

[**下载 Mac 原生试飞版 0.2.16**](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)　·　[**地图与涂装工坊**](workshop/README.md)　·　[**原生版操作**](native/Play-0216.txt)　·　[**原生版源码**](native/README.md)

</div>

## 原生试飞版 0.2.16

**当前可以下载 [Mac 版](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)。** Windows x64 安装版和免安装版已构建，等待真机验收，暂未公开下载。想看实现可以从 [Windows 桌面端](native/Tools/WinPlayer/README.md) 开始。想直接用浏览器玩的朋友，可以下载 [v2.1.3 单文件网页版](Airshift.html)，保存到电脑后用 Edge 或 Chrome 打开。

0.2.16 的两端共用 C++20 模拟核心。Mac 使用 Metal 和本地 WebKit，Windows 使用 Direct3D 11 和本地 WebView2。仓库保留虚幻引擎工程和接入代码，这两个独立桌面版本都不需要安装引擎。

选一架飞机，把来袭调成只有毒刺，试一次转弯。回机库按 O 看回放，下一轮换个时机交热诱。也可以换到防空车里，从对手的角度看这个动作。

| 下载 | 内容 |
|---|---|
| [Mac 原生版 · 299 MB](https://github.com/Ts1ngyun/Airshift/releases/download/native-0.2.16/Airshift-0.2.16-Mac-AppleSilicon.zip) | Apple 芯片，macOS 14 以上。内含霜湾群岛，可离线游玩。采用本机临时签名，未经 Apple 公证。 |
| [攀升 · 207 MB](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-Iceland-0.2.15.zip) | 自定义训练、摘车练习。 |
| [航天基地 · 547 MB](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-SpaceCenter-0.2.15.zip) | 自定义训练、分散配置的「全都是毒刺」。 |

解压本体后，在机库按 **G** 进入创意工坊。浏览、下载地图和涂装无须登录 GitHub。已有地图 ZIP 可以直接拖进机库或按 **I** 导入。安装后才会在支持的模式显示地图。**下载前请阅读[使用须知及免责声明](DISCLAIMER.md)与[素材来源](NOTICE.md)。** 工坊作品由各提交者负责。作者与维护者在法律允许的最大范围内免责，依法不能排除的责任不受影响。

新机库保留了实时 3D 模型。进入「训练设置」，顶部可以切换原版「简体中文」与「极其猫中文」。到「音画」先看例句，按「应用并返回」记住选择。语言只影响界面文本，按键、语音和飞行数值不变。详见[原生版说明](native/README.md)与[工坊操作](native/Tools/Workshop/README.md)。

![0.2.16 的狗斗机库](native/screens/hangar.png)

自有代码采用 MIT 授权。作者拥有权利的原创调校数据和练习部署采用[非商业资源授权](LICENSES/Airshift-NC.md)。来自《三角洲行动》的模型、贴图、音效和原始数据归原权利人所有。模拟器的飞行与制导逻辑包含自行实现的算法和估算值。这是独立练习项目，未获官方背书。涉及权利问题请[联系维护者](https://github.com/Ts1ngyun/Airshift/issues/new?template=rights.md)，核实后会采取相应措施。

---

## 网页与 Electron 版 v2.1.3

这里保留了网页版和 Electron 桌面版的下载、操作与构建步骤。两套版本独立编号。想试新机库和工坊，请看上面的原生版。

<div align="center">

**可完全离线游玩的低空飞行练习与防空规避模拟器**

[![Version](https://img.shields.io/badge/版本-v2.1.3-10b981?style=flat-square)](https://github.com/Ts1ngyun/Airshift/releases/tag/v2.1.3)
[![Platform](https://img.shields.io/badge/平台-Windows%20x64%20%7C%20macOS%20arm64%20%7C%20离线网页-2563eb?style=flat-square)](#下载与开始游玩)
[![Engine](https://img.shields.io/badge/技术栈-Three.js%20r187%20%C2%B7%20Electron%2045.7-111827?style=flat-square)](package.json)
[![Offline](https://img.shields.io/badge/运行模式-100%25%20本机离线-16a34a?style=flat-square)](#下载与开始游玩)
[![License: MIT](https://img.shields.io/badge/代码授权-MIT-f59e0b?style=flat-square)](LICENSE)

[下载与游玩](#下载与开始游玩) · [画面预览](#画面预览) · [核心特色](#核心特色) · [基本操作](#基本操作速查) · [开发与打包](#开发与打包) · [版本演进](#版本演进摘要) · [文档与授权](#文档导览)

</div>

> [!IMPORTANT]
> 本项目由玩家独立开发（[@Ts1ngyun](https://github.com/Ts1ngyun)），仅供个人离线娱乐与非商业飞行练习，**与游戏官方无隶属关系**。首次启动前须阅读并确认[游玩须知与免责声明](DISCLAIMER.md)。自有代码采用 [MIT 授权](LICENSE)，模型、贴图、音效与第三方数据的授权单独说明，转发整包或使用素材前请阅读[素材与第三方声明](NOTICE.md)。

---

## 项目简介

**掠空 AIRSHIFT** 是一款以 **Three.js** 打造的离线低空飞行练习工具，提供 **Windows / macOS 桌面独立版（内置 Electron）** 与 **单文件离线网页版（`Airshift.html`）**。

内置 **4 种机型**、**2 张低空地形地图**、**33 课 199 步结构化飞行教学**、**9 类来袭防空规避**、**双机狗斗**与**录像对照校准**。所有模型、场景、音效与练习曲线均已内嵌，不需要安装 Node.js，可以离线游玩。

---

## 下载与开始游玩

前往 [**v2.1.3 双端发行页面**](https://github.com/Ts1ngyun/Airshift/releases/tag/v2.1.3) 下载对应版本：

| 平台 | 下载包 | 启动方式 |
| --- | --- | --- |
| **Windows 10 / 11 x64** | [Airshift-v2.1.3-Windows-x64.zip](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-Windows-x64.zip) | 完整解压并保留同目录内所有文件，双击 `Airshift.exe` |
| **macOS Apple Silicon** | [Airshift-v2.1.3-macOS-arm64.zip](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-macOS-arm64.zip) | 解压后打开 `Airshift.app` |
| **单文件离线浏览器版** | [Airshift.html](Airshift.html) | 使用已启用硬件加速的 Edge 或 Chrome 打开 |

> [!NOTE]
> - **离线与存档**：桌面版与浏览器版均无须 Node.js，设置、键位与练习记录各自保存于本机，互不干扰。桌面版独立处理鼠标事件，可避免浏览器右键滑动手势干扰。
> - **签名与校验**：macOS 版采用本机临时签名（未经 Apple 公证），Windows 版未附发行者签名。运行前请核实来源并比对压缩包的 SHA-256 校验值。
> - **画质提示**：新存档默认使用低画质以兼顾流畅度。首次切换至精致画质时，着色器编译可能需要短暂等待。

---

## 画面预览

<table>
  <tr>
    <td width="50%" align="center">
      <img src="previews/f35-hangar-210.jpg" alt="训练大厅与 F-45A 机库" />
      <br /><sub><b>训练大厅与 3D 机库</b>（支持旋转缩放与四机型实时切换）</sub>
    </td>
    <td width="50%" align="center">
      <img src="previews/attack-seat-213.jpg" alt="突击直升机 3D 驾驶舱" />
      <br /><sub><b>突击直升机 3D 座舱与实时仪表</b>（v2.1.3）</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="previews/warning-213.jpg" alt="运输直升机座舱与导弹来袭告警" />
      <br /><sub><b>运输直升机座舱与来袭方向告警</b>（v2.1.3）</sub>
    </td>
    <td width="50%" align="center">
      <img src="previews/school206.jpg" alt="飞行教学与双机实操航迹" />
      <br /><sub><b>飞行教学与双机实操航迹图解</b>（33 课 199 步）</sub>
    </td>
  </tr>
</table>

---

## v2.1.3 重点更新

- **四机型 3D 座舱全面补齐**：按 `C` 切换进舱。突击直升机添加 3D 驾驶舱与实时双层仪表、固定翼更新舱内屏幕与 HUD 图集，运输直升机与侦察直升机补齐舱内表面细节。
- **驾驶位原声告警**：内置驾驶位原声与备用原声，可以在「视听 → 警报与音效」随时试听、切回旧版录音，或加载本机音频暂时替换。
- **默认键位更新与旧档兼容**：新存档默认采用 **「默认键位 · PC」**（左 `Shift` 抬头、左 `Ctrl` 压头、`Space` 加力）。原有存档与 **「作者预设 · Kiana」**（鼠标侧键俯仰）完整保留。
- 完整转换清单与仿真边界请参阅 [2.1.3 双端更新说明](2.1.3-双端更新.md)。

---

## 核心特色

### 四大机型与三维座舱
支持实时切换机型与独立保存手感倍率、键位、自动调平与视角回正开关：

| 机型 | 定位与特色 | 专属教学 |
| --- | --- | ---: |
| **侦察直升机（小鸟）** | 轻巧灵活、低空穿插与精细微调，支持近地隐匿 | 5 课 |
| **突击直升机（武直）** | 反载具火箭、线控导弹（1000 m 行程实时显示）与空空导弹，配备 3D 驾驶舱与双层仪表 | 3 课 |
| **运输直升机（鱼鹰／运直）** | 垂直起降与平飞模式切换（`Z` 键），重视惯性控制与座舱观察 | 4 课 |
| **固定翼战斗机（F-45A）** | 平飞 350 km/h、加力 450 km/h，支持垂直悬停、独立 3D 座舱、可动喷口与空战机动 | 21 课 |

### 多元训练模式
- **自定义训练**：集成打靶、规避与综合练习，9 类来袭武器、地面车辆、AA 30 mm 机炮与镭射标定共 12 项可自由勾选。另附「高威胁目标」计时触发机制。
- **狗斗模式**：与 AI 对手从地图两端相向入场，可指定或轮换对手机型，支持空空配装与击落换机。
- **系统化飞行教学（33 课／199 步）**：涵盖悬停、俯仰制动、垂直回环、单／双环、切圈、高低 Yo-Yo等机动。支持 0.5x–1x 示范慢放、逐步暂停、单步重练、实操航迹对照、双机实操与六段听音辨识测验。
- **录像对照与跟飞校准**：提供 13 组跨机型录像曲线对照与座舱跟飞模式，完成后可查看三轴输入复盘。另有动态数据面板查看实时转速、姿态与航迹。

### 地形、补给与告警系统
- **两张低空训练地图**：默认「**海崖矿区**」（串联西岸码头、山腰公路、矿区、输送廊与东部机场）与「**云脊峡谷**」（2.4 × 3 km 河谷、斜拉桥、跑道与灯塔），两图皆配置 4 处共用 30 秒冷却的空中补给点。
- **四阶段防空告警与反制**：依序区分**镭射锁定（内圈黄弧）**、**导弹预锁（外圈黄弧）**、**锁定完成（红弧实点）**与**导弹来袭（加粗红弧与警示图标）**。搭配热诱干扰（`X`）、快速修复（`G`）、地形屏蔽断锁与 30 米近地隐匿。
- **自定义选项**：内置三套键鼠预设、键鼠协同、可选游戏手柄支持、`Esc` 局内实时调整弹道与动力参数。外观可切换「三角洲载具模型」、自建低／高面，或导入本机静态 `.glb` 模型。

---

## 基本操作速查

以下为 v2.1.3 新存档默认的 **「默认键位 · PC」** 布局。可以在大厅「操控设置 → 键盘＆鼠标」自由修改，或切换为 **「作者预设 · Kiana」**（鼠标 4/5 侧键控制俯仰）与 **「Windows 主映射 · 02」**。

| 操作项目 | 默认按键 | 补充说明 |
| --- | --- | --- |
| **升力／加减速** | `W` / `S` | 旋翼机控制升降，固定翼控制油门 |
| **偏航（左右转向）** | `A` / `D` | 搭配鼠标左右微调偏航（可以在设置改为横滚） |
| **横滚（左右倾侧）** | `Q` / `E` | — |
| **俯仰（抬头／压头）** | 左 `Shift` / 左 `Ctrl` | 亦支持鼠标上下微调与方向键 `↓` / `↑` |
| **加力（固定翼）** | `Space` | 右 `Shift` 备用。连续 5 秒过热、冷却 4 秒 |
| **切换飞行模式** | `Z` | 运输直升机与固定翼切换垂直／平飞模式 |
| **座舱／越肩视角** | `C` / 鼠标右键 | 固定翼右键切换越肩，其余机型右键进舱。舱内右键放大 |
| **后视／座舱观察** | 按住 `V` | 固定翼与运输直升机舱内可独立转头观察，放开回正 |
| **热诱／快修** | `X` / `G` | 热诱立即清除告警并提供短暂免锁。快修回复机体耐久 |
| **手动标记／全图** | 鼠标中键（或 `T`） / 按住 `M` | 标记显示血量与三维距离 10 秒。按住 `M` 查看全图航迹 |
| **机身调平／暂停／指南** | `Alt` / `Esc`（或 `P`） / `H` | `Esc` 局内可实时微调手感、FOV 与弹道参数 |

---

## 开发与打包

构建网页版需要 **Node.js 24**，首次安装依赖包需要联网。直接下载成品游玩无需安装 Node.js。

### 本机构建与开发预览

```sh
# 安装依赖包、运行单元测试并构建 airshift.js 与离线版 Airshift.html
npm ci
npm test
npm run build

# 打开离线单文件预览（Windows 可直接双击 Airshift.html）
open Airshift.html
```

开发时若需实时自动编译并通过本机服务器预览 `index.html`：

```sh
./node_modules/.bin/esbuild src/entry.js --bundle --loader:=text --loader:.md=text --outfile=airshift.js --servedir=. --serve=127.0.0.1:8000
```

### 打包桌面版（Electron 45.7.0）

<details>
<summary><b>打包 Windows x64 便携包</b></summary>

准备 Python 3 与 [Electron 45.7.0 Windows 官方运行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-win32-x64.zip) 并放入 `.work/` 目录：

```sh
npm run build
python3 desktop/package_windows.py .work/electron-v45.7.0-win32-x64.zip ../Airshift-v2.1.3-Windows-x64.zip
```

</details>

<details>
<summary><b>打包 macOS Apple Silicon 应用程序</b></summary>

在 Apple Silicon Mac 上准备 [Electron 45.7.0 macOS 官方运行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-darwin-arm64.zip) 并放入 `.work/` 目录：

```sh
bash desktop/package_mac.sh .work/electron-v45.7.0-darwin-arm64.zip ../Airshift.app
codesign --verify --deep --strict ../Airshift.app
ditto -c -k --sequesterRsrc --keepParent ../Airshift.app ../Airshift-v2.1.3-macOS-arm64.zip
```

</details>

### 代码模块导览

<details>
<summary><b>查看主要模块与文件对应表</b></summary>

| 功能区块 | 主要文件 |
| --- | --- |
| 机型限高、配装数值与来源标记 | `src/tuning.js`、`src/magazine.js` |
| 飞行物理、状态、视角与计分 | `src/flight.js`、`src/jet-motion.js`、`src/rotor64.js`、`src/course-length.js`、`src/scoring.js` |
| 狗斗、地形、手感与本机外观 | `src/duel.js`、`src/region.js`、`src/feel.js`、`src/local-model.js` |
| 来袭动画、判定、告警与音效 | `src/arcade.js`、`src/alert-state.js`、`src/alert-hud.js`、`src/warning-ring.js`、`src/audio.js`、`src/alert-clips.js` |
| 机载／来袭模型与视觉特效 | `src/projectile-models.js`、`src/trail-styles.js`、`src/flight-fx.js`、`src/vapour.js`、`src/contact-fx.js` |
| 空中巡逻、补给点与地面单位 | `src/air-patrol.js`、`src/supply.js`、`src/stage.js`、`src/patrol.js`、`src/source-models.js`、`src/units.js` |
| 两张地图、渲染与仪表小地图 | `src/coast.js`、`src/coast-scene.js`、`src/valley.js`、`src/world.js`、`src/airframes.js`、`src/chart.js`、`src/instruments.js`、`src/hud.js` |
| 飞行教学、分步实操与键显 | `src/school.js`、`src/syllabus.js`、`src/lesson.js`、`src/key-display.js` |
| 录像对照、跟飞、复盘与校准 | `assets/motion/`、`src/flight-comparison.js`、`src/compare-panel.js`、`src/follow.js`、`src/capture.js`、`src/fit.js` |
| 大厅、配装、存档、键位与设置 | `index.html`、`style.css`、`src/main.js`、`src/hangar.js`、`src/loadout.js`、`src/bindings.js`、`src/settings.js` |
| 桌面端外壳与打包脚本 | `desktop/main.cjs`、`desktop/package_mac.sh`、`desktop/package_windows.py` |

</details>

### 验证与自动化测试

- **文件完整性校验**：在项目根目录运行 `shasum -a 256 -c SHA256SUMS.txt`（发行页同名文件仅校验 Windows ZIP）。
- **数值与录像对照**：运行 `npm run measure` 验证历史标注、四机型仿真值与回放曲线。单独复查固定翼悬停与其他录像可运行 `node qa/hover-reference.mjs` 与 `node qa/capture-reference.mjs`。
- **Playwright 界面测试（选用）**：
  ```sh
  npm install --prefix .work --no-save playwright@1.66.0
  export NODE_PATH="$PWD/.work/node_modules" CHANNEL=msedge
  node qa/notice-layout.cjs && node qa/desktop214.cjs && node qa/quick-tune.cjs
  ```
- **Windows 发行流程检查**：详见 [.github/workflows/windows-player.yml](.github/workflows/windows-player.yml)（核对 `desktop/windows.sha256` 并自动化验证启动、首次须知、WebGL 起飞与座舱切换）。
- 模型与贴图均已预先烘焙至仓库，一般构建无须原始素材目录。若需重新导入外观，请参阅[导入工具说明](tools/README.md)。

---

## 版本演进摘要

<details>
<summary><b>展开查看 v2.1.2 至 v6.3.0 主要更新历程</b></summary>

- **2.1.2 · 驾驶位与训练规则**：侦察与运输直升机添加 3D 座舱、固定翼补齐表面细节，接入新视角、瞄具、锁定提示、受击震动与伤害数据（可以在设置切回 2.1.1 对照）。详见[2.1.2 资料合并](2.1.2-资料合并.md)。
- **2.1.0 · 配置表与固定翼 3D 座舱**：默认激活配置表（含 23 条武器记录与 13 条旋翼曲线）。固定翼新模型添加独立座舱与可动喷口。详见[2.1.0 数据对照](2.1.0-数据对照.md)。
- **2.0.16 · 旋翼动力试飞**：旋翼机接入第 64 批 106 条曲线与仿真转速显示，强化放键惯性、反打与微调手感。
- **2.0.15 · F-45A 巡航动力**：接入第 16 批 49 条空中巡航蓝图曲线与 29 条镜头曲线，支持发动机转速仿真与速度上限分档。
- **2.0.11 – 2.0.7 · 操控与视角优化**：加入键鼠协同、可选游戏手柄（三种布局）、旋翼 ±15° 俯仰升力、固定翼垂直悬停偏航、线控 1000 m 实际行程计数、视角自动回正与机身自动调平独立开关。
- **2.0.6 – 2.0.5 · 地图、教学与对照系统**：添加「海崖矿区」地图、四处空中补给站、33 课 199 步飞行教学（含双机实操与听音练习）以及 13 组录像对照跟飞。
- **v6.3.0（历史版本）**：[Windows x64 试玩包](https://github.com/Ts1ngyun/Airshift/releases/download/v6.3.0/Airshift-v6.3-Windows-x64.zip) · [历史发行页面](https://github.com/Ts1ngyun/Airshift/releases/tag/v6.3.0)。

</details>

---

## 文档导览

- **操作与现况**：[完整操作指南](HANDOFF.md) · [2.1.3 双端更新说明](2.1.3-双端更新.md) · [已知限制](BLOCKERS.md) · [验证记录](TEST_REPORT.md)
- **数据与校准**：[2.1.2 资料合并](2.1.2-资料合并.md) · [2.1.0 数据对照](2.1.0-数据对照.md) · [2.0.6 录像对照报告](录屏对照-2.0.6.md) · [B 站飞行教学对照](B站飞行教学对照.md) · [手感校准建议](手感校准建议.md) · [数据与靶标](数据与靶标.md) · [来袭练习与版本对照](来袭练习与版本对照.md) · [实测录像清单](实测录屏清单.md)
- **音效与工具**：[音效与录音说明](assets/audio/README.md) · [素材导入工具说明](tools/README.md)

---

## 授权与免责声明

- **自有代码与开发文档**：采用 [MIT 授权条款](LICENSE)，保留著作权与授权声明即可自由使用、修改与分发。
- **第三方素材与媒体**：模型、贴图、游戏录音、结算配图、商标及第三方数据均归各自权利人所有，MIT 授权**不包含**上述素材之转授权。详见 [素材与第三方声明](NOTICE.md)。
- **免责与安全提醒**：本软件按「现状」提供，画面包含闪光、快速翻转与爆炸声效，请适度调整音量并注意游玩安全。完整条款请阅读 [游玩须知与免责声明](DISCLAIMER.md)。
