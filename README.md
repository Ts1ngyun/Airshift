# 掠空 AIRSHIFT 6.3

[下载 Windows x64 试玩包](https://github.com/Ts1ngyun/Airshift/releases/download/v6.3.0/Airshift-v6.3-Windows-x64.zip) · [全部发行文件及校验值](https://github.com/Ts1ngyun/Airshift/releases/tag/v6.3.0)

## 许可与使用范围

Airshift 自有代码采用 [MIT 许可证](LICENSE)，允许保留版权及许可声明后修改、分发和商用代码。作者用于非商业交流。模型、贴图、录音、第三方游戏数据及其他媒体不随代码授权，完整发行包的使用范围见[素材与第三方声明](NOTICE.md)。

## 开始游戏

Windows 10 / 11 x64 试玩包请完整解压，再启动 Airshift.exe。独立窗口自带 Electron，无需打开浏览器或安装 Node.js。按 F11 切换全屏。

源码版可用浏览器直接打开 [Airshift.html](Airshift.html) 离线试玩。这个单文件已经包含模型、场景、界面和[实测录屏清单](实测录屏清单.md)。推荐开启图形加速的 Edge 或 Chrome。

[操作指南与数据说明](HANDOFF.md) · [大厅截图](previews/lobby.jpg) · [配装页面](previews/loadout.jpg) · [测试记录](TEST_REPORT.md) · [待核对项](BLOCKERS.md)

## 6.3 试玩

- **操控**　默认鼠标左右偏航，单次连续滑动可微调约 8° 俯仰或 10° 水平角。用 ↑ / ↓ 做大幅俯仰，A / D 转向，Q / E 横滚。三种鼠标布局见[教学对照](B站飞行教学对照.md)。机头下压时旋翼仍可用 W 提升。各机型有独立速度上限，运直更重，固定翼平飞时的方向键响应更快。
- **视角**　C 切换座舱。按住 V 后视，B 为副键。[固定翼](previews/jet-glance.jpg)和[运直](previews/transport-glance.jpg)在座舱中按住 V 可以独立转头，松开回正。运直视野更窄。
- **模型和场景**　[小鸟侧面](previews/scout-side.jpg)及[四机型同尺度对照](previews/airframe-scale.jpg)。运直含旋翼的横向跨度约为小鸟的 3.2 倍。[峡谷](previews/canyon-high.jpg)增加岩层、岸线、水面、道路、工厂和树木细节。低画质在常用分辨率下提高了画面清晰度。
- **画面反馈**　[命中血条](previews/hit-tag.jpg)和[中键标记](previews/zoom-pin.jpg)同时显示车型、三维距离和剩余血量。坠毁后游戏暂停，查看[死亡记录](previews/debrief.jpg)，点「确认返回战斗」继续。本轮结算可展开往次记录。最后一次伤害只计实际扣掉的耐久。
- **地图**　移除中央补给。每局随机安排道路车、巡逻机、两辆 AA 和六处镭射反光，狗斗对手入场距离与转向也有变化。保留靶场校准车与指定靶距，复位不重抽整张地图。
- **配装与声音**　锁定、线控、雷达各 2 发，反载具 10 发，70 mm 16 发。调整散布、反载具下坠、25 mm 和 30 mm 的游戏节奏，收窄雷达末段判定。热诱生效期间不能新锁定玩家，已经追踪玩家的来袭会短暂偏转再直飞。保留 12 段录音，新增 15 种游戏反馈音效。

## 标记和键位

- 对准车辆或飞机，按鼠标中键或 T [手动标记](previews/pin.jpg)。金色菱形与血量保留 10 秒。再标同一辆取消，改标其他载具会切换。手动标记不改变配装选择或锁定状态。
- [命中后](previews/hit-tag.jpg)自动显示血条 4 秒，连续命中刷新时间。生命值按当前耐久占上限的百分比显示。手动标记与命中显示独立计时，同一载具只画一条。离开视野或被建筑和山体遮挡时隐藏，载具被清除或玩家复位时取消。
- 右键按住滑动可放大观察。独立窗口不加载浏览器手势或扩展。若操作系统装有全局手势工具，也可用 [L 键放大](previews/zoom-pin.jpg)。自定义键位可以在「操控设置 → 键位」中查看和修改。

## 6.1 试玩

- **实景视野**　驾驶[小鸟](previews/cockpit-scout.jpg)、[武直](previews/cockpit-heavy.jpg)、[运直](previews/cockpit-transport.jpg)或[固定翼](previews/cockpit-jet.jpg)，按 C 切换座舱。载具不显示外框、头顶距离、常驻血条或屏幕边缘定位。准星仍显示本机锁定进度，方向警报与小地图保留。
- **云脊峡谷**　沿[河谷](previews/canyon-high.jpg)向北飞可到达[北湾斜拉桥](previews/bridge-high.jpg)。山腰设有输送带和多级工业台地。桥下留有通道，桥面、桥塔与地形会阻挡飞行，细缆仅作装饰。
- **高威胁目标**　导弹规避、综合训练和狗斗中，默认连续存活 45 秒触发一次[标记通报](previews/marked.jpg)。右上角显示 30 秒倒计时，[期间来袭更频繁](previews/marked-live.jpg)。标记结束后重新累计存活时间，坠毁或复位重新计时。大厅「操控设置 → 练习 → 高威胁触发」可改为 15、30、45、60、90 秒或关闭。
- **状态音效**　已触发警报的来袭在擦过、甩开或热诱脱锁后继续飞行并报警，直到碰撞或射程耗尽。最后一枚消失后，提示立即切回当前锁定状态或停止。普通 AT4 静默，雷达进入末段后才报警。对比[增强后的光点](previews/gold-points.jpg)。
- **补给**　世界中只保留中心十字。靠近 0.5 秒开始补给，所有站点共用[30 秒冷却](previews/supply-cooldown.jpg)。停留时可持续回血，冷却结束后能再次补弹。提前离开再换点仍需等冷却结束。

## 大厅与配装

- **切换外观**　[大厅](previews/viewer-lobby.jpg)默认启用「三角洲模型」，包含[四种飞机和六种地面车](previews/fleet-viewer.jpg)。场景仍可设为低画质。之前单独选择过低面、高面和本地 GLB 的配置会保留。
- **试听原声**　「操控设置 → 视听 → 警报与音效」可以预听[12 段录音](assets/audio/README.md)。本机锁定音色有导弹、镭射两种，来袭警报优先。击落狗斗对手或击毁 AA 会播放高威胁目标清除通报。
- **调整锁定**　选空空或空对地配装，在「操控设置 → 弹道」或[暂停面板](previews/quick-lock.jpg)调整锁定半角与距离。默认半角 ±12°，可调 2°–30°。雷达没有这两项设置。
- **空空练习**　敌我默认锁定距离 350 米、射程 800 米、速度 390 米/秒。小鸟和武直可通过大幅机动避开，运直和固定翼单靠转向无法解除追踪。X 仍然生效，实际碰撞仍然扣血。速度和 45° 倾斜判定为本版试玩值。

[小鸟](previews/viewer-scout.jpg) · [武直](previews/viewer-heavy.jpg) · [运直](previews/viewer-transport.jpg) · [固定翼](previews/viewer-jet.jpg)

## 飞行与配装

- **按 Esc 调参**　[暂停面板](previews/quick-heavy.jpg)可调本机升力、主动下降率、飞行速度和松键下坠。主副炮各自调整弹速、射速和适用的下坠、装填或散热速度。调节后会直接显示数值，按机型和配装保存。设置对已经飞出的效果无影响。
- **飞行特效**　多数来袭有[黄色亮点](previews/model-point.jpg)，两类雷达保留[白烟](previews/model-smoke.jpg)，线控显示[火焰](previews/model-fire.jpg)。锁定提示在圆弧中间标出方向，桌面宽屏的状态框移到下方。
- **游戏数值**　反载具火箭弹默认射程 725 米、弹速 500 米/秒。AA 机炮射程 1000 米、弹速 800 米/秒，连续四发后过热，散热 6.5 秒。热量和冷却由每辆车独立计时。后两项时序为本作暂定值。

- **外观**　打开[图鉴](previews/trail-guide.jpg)比较九种来袭的侧面和正面。游戏中的[近景](previews/model-flight.jpg)会随动作留下一小段灰白淡烟，迎面时烟痕逐渐变淡。机载火箭弹和导弹使用同一套绘制方式。
- **小鸟空对地**　[配装页](previews/loadout.jpg)显示默认锁定距离 **250 米**。这是机体与目标的三维直线距离。实际锁定距离以当前射程为上限。默认开局离地 400 米，地面目标通常超出锁定距离。可在「操控设置 → 练习」选择较低的起始高度。
- **AA 主炮**　综合训练的两种副炮配装都有 30 mm 机炮。受击后，右下角会单独显示[机炮来源和扣血量](previews/aa-hit-3.jpg)。纯规避模式不加入地面机炮。

## 警报与操控

**看四种提示**　选侦察直升机，在「操控设置 → 练习」选起始离地高度 120 米。进入「导弹规避」选第 2 项，开局按住空格悬停。前 5 秒免锁定。之后可以依次看到以下四个状态。

| 状态框 | 圆环和声音 |
|---|---|
| [黄色 · 镭射锁定](previews/alert-laser.jpg) | 内圈黄弧持续指示镭射方向，读条和挂锁使用不同录音 |
| [黄色 · 导弹锁定中](previews/alert-pending.jpg) | 外圈黄弧逐渐展开，播放预锁定录音 |
| [红色 · 导弹锁定](previews/alert-lock.jpg) | 锁定完成，显示实心点和红弧，切换为锁定完成录音 |
| [红色 · 导弹来袭](previews/alert-live.jpg) | 红弧加粗，出现警示图标并切换到来袭录音 |

镭射来源仍有效时，内圈始终保持黄色。画面只显示当前最紧急的一个状态框。来袭结束后，若仍有镭射挂锁，就恢复黄色「镭射锁定」。机载锁定类配装的准星进度也按黄、红两色切换。

**换声音**　在「操控设置 → 视听 → [警报与音效](previews/alert-clips.jpg)」中可以预听来袭、本机锁定、70 mm 发射声及高威胁语音。选择本地音频可替换对应阶段，每段最长 10 秒、最大 4 MB。文件只在本页内存中处理，刷新后恢复内置录音。

**看模型**　大厅切换[来袭类型](previews/menu-1366.jpg)时，左侧预览会显示该项的斜侧面和正面。打开「操控设置 → 导弹 → 外观图鉴」，点图放大。九种来袭都有侧上方、正面和背面图。进入「导弹规避」就能看到同一套哑光模型。可对比细长外形、翼片数量和位置、窄色带和尾部轮廓。图鉴只展示模型，飞行特效在训练中显示。远处会适当放大，碰撞判定不随显示大小变化。

[图鉴](previews/trail-guide.jpg) · [低画质同场对照](previews/silhouettes.jpg) · [常驻空中单位](previews/air-patrol.jpg) · [狗斗高差](previews/duel-height.jpg)

**看方向**　准星圆环在来袭一侧亮起，同向多发会分层显示。按住 V 后视，亮弧和警报声像随视角翻转。默认隐藏名称和代号。机体受击后可查看来源和耐久变化。

**试热诱**　每局开头 5 秒无法被锁定，复位不会重新计时。按 X 会取消读条，所有已锁定的来袭各自小幅随机偏转一次，随后直飞。接下来 5 秒无法新锁定，仍然会受到碰撞伤害。冷却从按键起算 30 秒。已经发出的对象不会跟着后续换锁转移到新目标。

**选高度**　固定翼默认离地 600 米，其他三种机型默认 400 米。四机型垂直升力基准调高 15%，保留已保存的倍率。手动起始高度优先，选「按机型」即可恢复默认。部分地面单项在高空超出练习距离，可在「操控设置 → 练习 → 起始离地高度」选 120 米再进场。

## 飞行和补给

**直接试补给**　选 F-45A，在「操控设置 → 练习」把起始离地高度设为 350 米。进入靶场训练，保持初始方向平飞，越过地图中心后继续飞到北湾。停留满 0.5 秒补满弹仓。四处补给分别位于北湾、南谷、东部机场和西岭。

[补给点全景](previews/supply.jpg) · [进入范围补给](previews/supply-active.jpg) · [加力过热](previews/boost.jpg)

- **固定翼**　平飞按住左或右 Shift 即可加力，空格仍可用。连续 5 秒过热，冷却 4 秒后恢复。标准难度的单环练习中，加力可触发「加力脱离」。垂直模式松键下沉减缓。「飞行手感」可以按机型分别调整升力、主动下降率、松键下坠。
- **巡逻与狗斗**　小鸟、武直、运直、固定翼的巡逻离地高度分别为 200、410、450、600 米。狗斗按机型高度入场，转弯中会有起伏。导弹规避的混合、第 8 和第 9 项有常驻的武直和固定翼，警报消失后仍能看到它们。
- **武直与配装**　反载具火箭弹的游戏速度提高、下坠减小。线控跟随准星更快，切走时保持切换瞬间的方向，切回后继续跟随，可反复切换。「操控设置 → 导弹 → 外观图鉴」可放大对照 9 类来袭、5 类地面载具与 11 种机载配装。
- **耐久**　G 快修在 2 秒内持续回复最多 35 点，冷却 20 秒。补给点半径 105 米，中心离地 350 米。四处共用 30 秒冷却，受击只会暂停补给回血 3 秒。补给不重置热量及技能冷却。

## 综合训练与配装

- **地面车辆**　选择「综合训练 → 混合」。15 辆普通车辆错峰出发，随后随机行驶、掉头和停车。普通车只在距飞机 400 米以内且仰角不超过 30° 时开火，AA 沿用 80° 和自己的距离限制。两辆 LAV-AA 各自停在固定位置，清除后约 20 秒在远处补位。每次入场独立抽取副炮，双发占 75%，雷达占 25%。单项练习按所选题目固定配装。打开[练习设置](previews/ground-settings.jpg)可调整 AA 准度和移动靶速度。
- **近地隐匿**　除 CSV-35 运直外，离地不超过 30 米时显示[状态标记](previews/low-flight.jpg)。只阻止新锁定，已有读条、在途来袭和车辆的非锁定判定仍然有效。
- **过热与装填**　7.62 mm 机枪和三种机炮只看[热量条](previews/heat.jpg)。火箭弹和导弹使用有限弹仓，从第一发起[自动逐发装填](previews/refill.jpg)。切换配装槽后计时继续，暂停时冻结。详见[配装时间表](HANDOFF.md#装填与连发)。
- **连发与雷达**　空空和空地首次锁定用时 1.1 秒，同一有效目标每秒可连发一次。固定翼雷达无需预先锁定。两种雷达来袭在距离有效目标 100 米内才转向，同时触发[红色圆弧](previews/alert-live.jpg)和声音。没有目标时沿直线继续飞行。
- **来袭提示**　[导弹设置](previews/missiles.jpg)列出九项来源和代号，可逐项改速度、还原及开启名称。各处镭射步兵的反光和黄色挂锁独立存在，清除其中一处不影响其他位置。普通 AT4 静默，毒刺来源在发出后保留 5 秒。擦过后仍保持移动和碰撞检测，直至射程耗尽或碰撞。
- **载具模型**　在[视听设置](previews/units.jpg)中单独选[自建低面](previews/fleet-low.jpg)或[自建高面](previews/fleet-high.jpg)。四种飞行器与六种地面车可分别导入本地 GLB。另有内置[三角洲载具外观](previews/fleet-viewer.jpg)，无需导入。

[道路车辆近景](previews/road.jpg) · [停靠中的 AA](previews/aa-park.jpg) · [镭射步兵反光](previews/laser-glint.jpg) · [固定翼配装](previews/jet-rack.jpg)

## 机库和地图

1. 选「突击直升机」或「F-45A」，打开[配装](previews/duel-rack.jpg)，把副炮换成「空空导弹」。选「狗斗模式」后开始，数字 2 切换副炮。击落后 3 秒换机。小鸟可以参加，运直只开放自由飞行和规避。
2. 点配装页的「调整弹道」或在暂停菜单打开「操控设置 → 弹道」。可以分别调整[每件装备的速度和下坠](previews/feel.jpg)。单件倍率和全局倍率相乘，已经发出的效果保留原始设置。配装不同，可调项目也不同。
3. 「操控设置 → 练习 → 耐久规则」默认使用 [Viewer 对照](数据与靶标.md)，可切回经典 5.2。设置在本地保存，耐久规则只能在大厅切换。
4. 「操控设置 → 视听」可切换低、中、高画质。新存档默认低画质，已有画质设置继续保留。展开「导入本地载具模型」可导入你有权使用的静态 GLB。默认在刷新后清除。勾选「在此浏览器记住此模型」可按载具保存文件和朝向。模型替换不影响碰撞。
5. 云脊峡谷扩大至 2.4 × 3 公里，东侧有[跑道和机库](previews/runway-high.jpg)，北湾有[灯塔](previews/bay-high.jpg)。小地图中跑道为浅蓝线，灯塔为黄色圆点。

[狗斗画面](previews/duel-pass.jpg) · [换机](previews/duel-high.jpg) · [本地机模](previews/local-model.jpg)

## 来袭练习

进入「导弹规避」或「综合训练」后，可选九类来袭或混合。G 快修，X 热诱，Mac 上按 delete（退格）返回起点。镭射持续显示黄色内弧，导弹锁定和来袭使用各自的红色外弧。普通 AT4 动画加快约 10%，依旧静默。标枪在普通转向时会继续跟随。擦身而过的模型继续飞行，碰撞或飞完射程才结算。

[本次游戏资料与暂定值](来袭练习与版本对照.md) · [锁定画面](previews/alert-lock.jpg) · [双发](previews/alert-pair.jpg) · [热诱](previews/alert-flare.jpg)

## 飞行手感

小鸟选「操控设置 → 飞行手感 → 教学 · 鼠标偏航」可体验新版。鼠标前推抬头，左右偏航，横滚按键采用约 145% 的估算值。想只改横滚，可单独切换「小鸟键盘横滚」。默认保留经典操纵杆。

按住 Option / Alt 调平并保留升降，按住 V 后视，C 切换座舱。运直和固定翼按 Z 切换模式。第一人称三轴可以分别调节。详见 [B 站公开教学对照和时间点](B站飞行教学对照.md)。

[教学预设](previews/tutorial.jpg) · [后视](previews/rear.jpg) · [固定翼平飞](previews/jet-cruise.jpg) · [运直平飞](previews/transport-cruise.jpg)

## 继续开发

使用 Node.js 24，在解压后含 package.json 的目录运行。首次安装依赖需要联网。

```sh
npm ci
npm test
npm run build
open Airshift.html
```

Windows 开发时可把最后一步换成双击 Airshift.html。请让 npm 安装当前系统对应的 esbuild 可选依赖。换系统或芯片时重新执行 `npm ci` 即可。

### 生成 Windows 便携包

使用 Python 3 和 [Electron 45.7.0 官方运行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-win32-x64.zip)，把该 ZIP 放到 .work 目录。执行以下命令。脚本按官方 SHA-256 校验输入，保留原可执行文件、依赖和许可，附带简中、繁中和美式英文语言资源。

```sh
npm run build
python3 desktop/package_windows.py .work/electron-v45.7.0-win32-x64.zip ../Airshift-v6.3-Windows-x64.zip
```

### 开发预览

修改源码后运行 `npm run build`，再刷新游戏。构建会更新 airshift.js 和 Airshift.html。若需要开发时自动编译，可执行以下命令预览 index.html。

```sh
./node_modules/.bin/esbuild src/main.js --bundle --loader:.md=text --outfile=airshift.js --servedir=. --serve=127.0.0.1:8000
```

| 要修改的内容 | 入口 |
|---|---|
| 机型限高、配装、数值与来源标记 | src/tuning.js |
| 弹仓与过热 | src/magazine.js |
| 机载与来袭模型、曳光 | src/projectile-models.js、src/trail-styles.js、src/flight-fx.js、src/vapour.js |
| 常驻空中单位、空中补给点 | src/air-patrol.js、src/supply.js、src/supply-models.js |
| 地面单位、停车与移动 | src/stage.js、src/patrol.js、src/source-models.js、src/units.js |
| 游戏状态、物理、靶标与计分 | src/flight.js、src/scoring.js |
| 狗斗、地形、手感与本地外观 | src/duel.js、src/region.js、src/feel.js、src/local-model.js |
| 来袭动画、机体判定与警报 | src/arcade.js、src/alert-state.js、src/alert-hud.js、src/audio.js、src/alert-clips.js |
| 大厅与配装 | index.html、style.css、src/hangar.js、src/loadout.js |
| 录屏清单和三项模拟值 | 实测录屏清单.md、src/capture.js、src/fit.js |
| 受击明细与返回战斗 | src/debrief.js、src/flight.js、src/main.js |
| 标记与临时血条 | src/vehicle-tags.js、src/bindings.js、src/hud.js |
| 桌面版 | desktop/main.cjs、desktop/package_windows.py |
| 渲染与仪表 | src/world.js、src/valley.js、src/airframes.js、src/targets.js、src/hud.js |
| 存档、键位、设置 | src/main.js、src/bindings.js、src/settings.js |

## 验证

- `shasum -a 256 -c SHA256SUMS.txt` 检查发行包内原始文件，编辑或重新打包后校验值可能变化。
- `npm run measure` 输出小鸟教学片段与两种预设的横滚比较、原工程武直标注对照和四机型模拟值。 `node qa/handling.mjs` 比较本地第三版与第五版。
- 可选的桌面和触屏模拟测试使用 Playwright。以下命令以 Mac 上的 Microsoft Edge 为例，已安装 Chrome 时可改用 `CHANNEL=chrome`。截图只写入 .work。

```sh
npm install --prefix .work --no-save playwright@1.66.0
export NODE_PATH="$PWD/.work/node_modules" CHANNEL=msedge
node qa/browser.cjs
node qa/setup.cjs
node qa/hangar.cjs
node qa/quick-tune.cjs
node qa/ceiling.cjs
node qa/round.cjs
node qa/tutorial.cjs
node qa/alerts.cjs
node qa/alert-clips.cjs
node qa/duel.cjs
node qa/systems.cjs
node qa/units.cjs
node qa/viewer-play.cjs
node qa/marked-view.cjs
node qa/vehicle-view.cjs
node qa/debrief-view.cjs
node qa/airframe-scale.cjs
node qa/cockpit-view.cjs
node qa/scenery.cjs
node qa/fleet.cjs
node qa/valley-units.cjs
node qa/boost-view.cjs
node qa/supply-view.cjs
node qa/trail-view.cjs
node qa/patrol-view.cjs
node qa/silhouettes.cjs
node qa/arrival-menu.cjs
```

载具网格、贴图已烘焙到仓库。常规构建无需原始模型目录。要更新这批外观，可参考[导入工具说明](tools/README.md)。

修改来袭模型后，可用上面的 Playwright 环境重新生成大厅的双视图和设置页图鉴。两张图片都嵌入离线 HTML。

```sh
node qa/trail-view.cjs
cp ".work/$CHANNEL-arrival-views.png" assets/arrival-views.png
cp ".work/$CHANNEL-trail-guide.jpg" previews/trail-guide.jpg
npm run build
node qa/arrival-menu.cjs
```
