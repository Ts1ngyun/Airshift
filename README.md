# 掠空 AIRSHIFT 2.1.3

作者 GitHub [@Ts1ngyun](https://github.com/Ts1ngyun) · [双端发行版与校验值](https://github.com/Ts1ngyun/Airshift/releases/tag/v2.1.3) · [操作指南](HANDOFF.md)

| 平台 | 便携包 | 运行 |
| --- | --- | --- |
| Windows 10 / 11 x64 | [Windows ZIP](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-Windows-x64.zip) | 完整解压并保留所有文件，双击 Airshift.exe |
| macOS Apple Silicon | [Mac ZIP](https://github.com/Ts1ngyun/Airshift/releases/download/v2.1.3/Airshift-v2.1.3-macOS-arm64.zip) | 解压后打开 Airshift.app |

两端可离线使用，无需安装 Node.js。Mac 版为本机临时签名，未经公证。Windows 版没有发布者签名。请核实来源并比对压缩包的 SHA-256。

## 2.1.3 · 四机型座舱与告警原声

按 C 进入座舱。武直加入三维驾驶舱和实时仪表，固定翼更新屏幕，鱼鹰和小鸟更新舱内表面。驾驶位警报采用所提供的媒体。「视听」可换回录音。详见[转换内容和模拟范围](2.1.3-双端更新.md)。

新存档默认左 Shift 抬头、左 Ctrl 压头、空格加力。老存档和 Kiana 侧键布局保留。在「操控设置 → 键盘＆鼠标」切换。

![武直座舱](previews/attack-seat-213.jpg)

![鱼鹰座舱与来袭提示](previews/warning-213.jpg)

[首次打开时](previews/notice211.jpg)要阅读[游玩须知与免责声明](DISCLAIMER.md)，勾选知悉后进入大厅。窗口较小时请先向下滚动读完正文。须知更新后会再次提示，也可以随时在大厅底部重看。确认仅在本机保存。离线 HTML 和桌面版分别记录。Mac 版适用于 Apple Silicon。

[MIT 许可](LICENSE)适用于自有代码和配套开发文档。模型、音效、图像、商标和第三方数据的权利单独处理，分享整包前请查看[素材与第三方声明](NOTICE.md)。本项目由玩家独立开发，非官方产品。

离线低空飞行练习，支持四种机型、两张地图和 33 节飞行课。用 Three.js 绘制场景，桌面版自带 Electron 运行环境。

## 2.1.2 · 驾驶位与训练规则

默认 C 进舱。小鸟和鱼鹰加入三维座舱，固定翼补上表面细节。视角、瞄具、锁定提示、受击震动、补给与伤害已接入新资料。在「操控设置 → 练习 → 座舱与规则」切回 2.1.1 可对照手感。详见[资料合并与边界](2.1.2-资料合并.md)。

![鱼鹰驾驶位](previews/transport-seat-212.jpg)

## 2.1.0 · 配置表与三维座舱

- 大厅「操控设置 → 练习 → 训练参数」默认启用配置表，可切换到 2.0.16。沿用原来的个人键位与各机型倍率。
- [固定翼新模型](previews/f35-hangar-210.jpg)含独立座舱与可动喷口。按 C 切视角。选择「三角洲 · 载具模型」可使用三维座舱，其他模型保留旧仪表。
- 本次接入 23 条武器记录和 13 条旋翼曲线。武直线控 100 m/s，间隔 2 秒，逐发补弹 20 秒。武直和固定翼空空锁距分别为 350 / 450 米。热诱按 7 / 25 秒、快修按 5 / 20 秒试算。
- [训练参数对照](2.1.0-数据对照.md) · [操作指南](HANDOFF.md) · [验证记录](TEST_REPORT.md)。历次变更里的旧数值用于版本比较。

## 2.0.16 · 旋翼动力试飞

- 小鸟、武直与玩家版运直在「录屏校准 · 惯性」下默认启用[第 64 包 · 机型曲线](previews/rotor216.jpg)。在「操控设置 → 飞行手感」或局内按 Esc，找到「旋翼动力」即可切回 2.0.15，选择按机型保存。原来的经典档和固定翼巡航均保留。
- 试试松键后的惯性、反打、鼠标微调和升降。运直悬停与平飞切换用时 1 秒。打开「练习 → 飞行数据」，宽屏左下角可查看[模拟转速](previews/transport216.jpg)。
- 新增 106 条曲线、282 个关键点，当时缺少的升力、横向加速度曲线及武直三轴阻尼已在 2.1.0 补入。静态数据的单位和运算顺序尚待核实。[新旧档对照](TEST_REPORT.md) · [试飞方法](HANDOFF.md)

## 2.0.15 · F-45A 巡航动力

- 在「操控设置 → 飞行手感 → 录屏校准 · 惯性」使用[Flight 16 · 巡航动力](previews/cruise215.jpg)。局内 Esc 可切换 2.0.14、2.0.13 两档。原来明确选用 2.0.13 的存档仍保留该选择。
- 发动机从 5,000 RPM 开始，根据油门升降转速。坡度、机翼姿态和侧滑影响速度与掉高。「练习 → 飞行数据」能查看[实际模拟转速](previews/boost215.jpg)。速度倍率 100% 时，水平全油门 350 km/h，加力 450 km/h。
- 巡航使用第 16 批 F-45A 的全部 49 条空中巡航蓝图曲线和 29 条有关键点的镜头曲线。固定翼悬停、触地和其他机型保持原算法。数据为静态导出，运行单位和计算顺序仍有估算。[校验、回放与限制](TEST_REPORT.md) · [试飞方法](HANDOFF.md)

## 2.0.14 · F-45A 巡航试飞

- 在「操控设置 → 飞行手感」选择「录屏校准 · 惯性」。[固定翼巡航](previews/cruise214.jpg)默认使用 Flight 16 随速响应。局内按 Esc 可切回 2.0.13 原响应，保留个人键位和灵敏度。
- 巡航起转、反打、松键和瞄准微调使用项目提供的曲线。保持原有 350 / 450 km/h 平飞与加力上限。固定翼悬停和其他机型的飞行响应保持原样。
- [录屏对照](previews/roll214.jpg)新增短按横滚、俯仰反打、压头转向和拉起松键。记录来自同一段带按键的飞行，数值是样本拟合误差。[测量结果与限制](TEST_REPORT.md) · [试飞方法](HANDOFF.md)

## 2.0.13 两组 Windows 键位与鼠标对照

- [两份 04 资料的核对结果](Flight-04-资料核对.md)说明实际应用的控制项与仍缺的素材。默认键位、作者预设和手动改键保留。
- [Windows · 04 A 与 04 B](previews/keys213.jpg)在「操控设置 → 键盘＆鼠标」切换。A 继承旧版 Windows 主映射。B 的直升机可按左 Shift 左滚、左 Ctrl 右滚，S 下降、右 Shift 加力。固定翼沿用相同主映射。
- [灵敏度页](previews/sensitivity213.jpg)新增两项可选鼠标对照。纵向微调 ×1.125，固定翼座舱倍率 50%。默认关闭，仅按配置比值做试验。已有操作和试飞步骤见[操作指南](HANDOFF.md)。

## 2.0.12 键位预设

「操控设置 → 键盘＆鼠标」可选以下三套。已有键位保留，手动改键后可用「我的键位」找回。

- [默认键位 · PC](previews/pc-keys-213.jpg)用于新存档和重置本页。旧版方向键布局可单独选择。
- 「作者预设 · Kiana」独立保留鼠标 4 压头、鼠标 5 抬头和固定翼 Caps 观察。
- [Windows 主映射 · 02](previews/pc212.jpg)来自通用配置快照，未确认出厂状态。直升机空格与 W 都增加升力，辅助悬停用 F。固定翼鼠标左右微调横滚，直升机微调偏航。切回其他预设会恢复之前的鼠标方向，保留灵敏度。

## 2.0.11 键鼠协同与可选手柄

- 在「操控设置 → 飞行手感」或局内 Esc 切换「键鼠协同」，按机型保存。新存档和原有录屏校准加座舱随动的组合默认开启。可在同一架飞机上关闭协同，对比 2.0.10 手感。
- 按键负责主要转向，反向鼠标微调保留已建立的转动方向。切座舱时清除上一视角剩余的鼠标输入，保留按键、机身倾角和惯性。固定翼和运直巡航动力保持不变。
- 武直的录屏校准档微调了 A / D 短按响应。「录屏对照 → 座舱 · 短按偏航」可以叠加[另一档曲线](previews/key-mouse211.jpg)。这一段只重放键显，俯仰取自画面，无法测出鼠标硬件倍率。
- [手柄](previews/controller211.jpg)默认关闭。标准、左手和传统三种布局可调死区和俯仰方向。设置页可看四轴输入，配图使用模拟设备。菜单和教学保留键鼠操作。

## 2.0.10 旋翼机升力

- 小鸟、武直和垂直模式的运直在机身正立时，俯仰从 −15° 到 +15° 都能给升力，包括两个端点。按住升力键（默认 W）后，原有下降速度会逐渐减小。抬头超过 15° 后升力逐步减弱，18° 起沿用原有掉高表现。
- 进入[飞行教学 → 小鸟 → 俯仰与升降](previews/lift-lesson210.jpg)，用鼠标微调低头和抬头，两次各爬升 6 米。提示显示实际俯仰角、升降率和当前键位。固定翼的两种模式、运直平飞、松键和主动下降保持原样。

## 2.0.9 悬停与行程显示

- 固定翼进入垂直模式后，A / D 让机头朝机身的左侧或右侧偏转，Q / E 继续控制横滚。可在[越肩视角](previews/hover209.jpg)和[座舱](previews/seat209.jpg)试同一段输入。保留原有平飞和运直操控。
- 武直线控按实际走过的空间路径累计，默认上限 1000 米。右下角[逐发显示行程](previews/two209.jpg)和状态。区分[到达射程](previews/course209.jpg)、命中、碰撞、建筑和[地形](previews/ground209.jpg)。切换配装或视角时继续计数。
- [操作指南](HANDOFF.md) · [录像回放和实包检查](TEST_REPORT.md)

## 2.0.8 固定翼试飞

- 固定翼在「Kiana · 座舱微调」下减缓俯仰起转与反向速度，持续输入速度也降低。巡航动力、升力、速度、偏航和横滚沿用 2.0.7，运直手感保持原样。
- 固定翼右键切换[越肩](previews/shoulder208.jpg)，C 切换[座舱](previews/roll208.jpg)。机身倾斜时切入座舱，第一帧就保留当前倾角。机尾跟随、[加力](previews/power208.jpg)和[机翼凝结尾迹](previews/pitch208.jpg)随操纵变化，细微振动可在「视听」里关闭。
- 在「视听 → 地面载具涂装」可切换[霜灰](previews/arctic208.jpg)、[沙岩](previews/sand208.jpg)与[原始皮肤](previews/native208.jpg)。武直线控在游戏里的默认行程改为 1000 米。
- [试飞方法](HANDOFF.md) · [录像量测与验证范围](TEST_REPORT.md)

## 2.0.7 试飞

- 按 Esc 打开[飞机参数](previews/esc207.jpg)。默认开启「视角自动回正」。小鸟、武直和垂直模式的机尾视角越过竖直方向后会平滑恢复天空在上的构图，座舱继续跟随机身。对比同一倒飞姿态的[开启画面](previews/horizon-on207.jpg)和[关闭画面](previews/horizon-off207.jpg)。
- 固定翼和运直在座舱松开自由观察键后，视线在约 0.24 秒内回到正前。回正期间再次按住可以从当前方向接着看。关闭视角自动回正后，恢复旧版的即时复位。
- 「机身自动调平」独立控制松手后的姿态。两个开关按机型保存。升级保留旧版的调平偏好和自定义键位。
- 每处镭射只在该处[锁定时](previews/glint-on207.jpg)显示反光。[解除后](previews/glint-clear207.jpg)光点消失，场景里的单位保留。

## 开始游戏

- Apple Silicon Mac 打开 Airshift.app。本机临时签名，未做 Apple 公证。
- Windows 10 / 11 x64 完整解压便携包，保留同目录的文件，再双击 Airshift.exe。桌面窗口独立处理鼠标，避免浏览器的右键滑动手势。具体测试范围见[验证记录](TEST_REPORT.md)。
- 单文件版直接打开 [Airshift.html](Airshift.html)。建议使用开启图形加速的 Edge 或 Chrome。模型、场景、声音与练习曲线均已内置。

玩游戏不需要安装 Node.js。存档随浏览器或桌面应用的本地存储保存，两者互相独立。在「操控设置」里改键和调参，各机型可以分别保留飞行设置。默认低画质。首次启用精细画质时可能需要等待着色器编译。

[操作指南](HANDOFF.md) · [对照报告](录屏对照-2.0.6.md) · [验收记录](TEST_REPORT.md) · [已知限制](BLOCKERS.md) · [素材与许可](NOTICE.md)

## 先试座舱手感

1. 在[训练大厅](previews/lobby206.jpg)选小鸟，打开上方「录屏对照」。新存档使用「Kiana · 座舱微调」。以前改过手感的玩家可在「操控设置 → 飞行手感」手动切换。
2. 在「座舱 · 机头朝向」里点「座舱跟飞」。先以半速看[示范](previews/follow206.jpg)，再按自己的键位跟飞。绿色短线显示参考倾角，实际输入会亮黄。结束后点「返回对照」查看[三轴复盘](previews/review206.jpg)。武直可用「座舱 · 短按偏航」。
3. 想单独试切换视角，在自定义训练里取消所有来袭。C 切换座舱，固定翼点右键切换越肩，其他机型点右键进舱。舱内点右键切换放大。A / D 偏航、Q / E 横滚，鼠标左右和上下分别微调偏航和俯仰。作者预设用鼠标 4 压头、鼠标 5 抬头，方向键 ↑ / ↓ 也可用。
4. 按住 M 看[全图](previews/map206.jpg)。三角是机头，黄线是实际移动方向，绿线是最近 6 秒航迹。打开「练习 → 飞行数据」，小地图也会显示这两条线。即使关闭小地图仍可按住 M 查看全图。

[座舱](previews/cockpit206.jpg) · [机外](previews/outside206.jpg) · [配装](previews/loadout206.jpg) · [录屏曲线](previews/compare206.jpg) · [自定义键位](previews/keys206.jpg)

## 2.0.6 起的其他变化

- 小鸟与武直重新调整了轻点、持续按住和松键后的转动。按键与鼠标侧键依据事件时间计算，降低帧率波动对短按的影响。见[短按测试](录屏对照-2.0.6.md#短按与刷新率)。
- 默认场景「海崖矿区」串联[西岸码头](previews/port206.jpg)、山腰公路、泵站、矿区、输送廊和东部机场。地形参考了玩家提供的场景观感，采用自行设计的路网与高差。左下角仍可选「云脊峡谷」。
- 四个[空中补给点](previews/supply206.jpg)只显示中心标记，近处补充距离与进度。停留 0.5 秒补满弹仓并持续恢复耐久，受击暂停恢复，四站共用 30 秒冷却。
- 改进[来袭图标](previews/inbound206.jpg)、命中闪光、碎屑和[连续得分](previews/hit206.jpg)，更新六段[游戏录音](assets/audio/README.md)。死亡记录按致命一击显示对应配图，确认后才会重新入场。
- [飞行教学](previews/school206.jpg)保留四种机型 33 课、199 步。先选飞机和课程，再开始示范或实操。支持逐步暂停、重练单步、听音和双机对练。键显跟随当前绑定。
- 录屏对照共 13 张图，涵盖小鸟、武直和固定翼。运直沿用原来的机身动力，提供「飞行校准」。录像没有记录原始鼠标计数，局部回放误差无法代表全部飞行手感。

## 许可与使用范围

Airshift 自有代码采用 [MIT 许可证](LICENSE)，保留版权与许可声明后可以修改、分发和商用代码。作者用于非商业交流。模型、贴图、游戏录音、结算配图、第三方游戏数据及其他媒体独立授权。详见[素材与第三方声明](NOTICE.md)。

<details>
<summary>历史说明与旧版截图，操作以 2.1.3 指南为准</summary>

历史版本 6.3　[Windows x64 试玩包](https://github.com/Ts1ngyun/Airshift/releases/download/v6.3.0/Airshift-v6.3-Windows-x64.zip) · [历史发行文件](https://github.com/Ts1ngyun/Airshift/releases/tag/v6.3.0)

## 2.0.5 机库与教学

在[机库](previews/lobby.jpg)切换机型，拖动机身旋转，滚轮缩放，双击或点「视角复位」恢复构图。进入飞行后机库停止绘制。按默认 100% 速度倍率，固定翼[平飞](previews/normal204.jpg)上限 350 km/h，[加力](previews/boosted204.jpg)上限 450 km/h，松开后逐渐减速。

进入「飞行教学 → 选择教学机型」，先[选择飞机](previews/select205.jpg)，再选项目。整个选课过程不会开始计时或捕获鼠标。点数字看每一步的键位、读数和航迹。点图右上角切换投影，点「观看示范」或「开始实操」才会开始飞。

| 机型 | 课数 | 练习 |
|---|---:|---|
| 固定翼 | 21 | 垂起、[loop](previews/loopBrief205.jpg)、反向 loop、单环、双环、[切圈与高悠悠](previews/catalog205.jpg)、低悠悠等 |
| 小鸟 | 5 | 悬停、升降、偏航、横滚和收杆 |
| 武直 | 3 | 惯性、俯仰制动和偏航配合 |
| 运直 | 4 | 低速、座舱观察、倾转与提前收杆 |

固定翼的「双机实操」从第 16 课开始。第 17、18 课由两机从不同方向入场，第 19 课对比切圈与宽弧，第 20、21 课看高度与速度的变化。[红机](previews/yo205.jpg)独立按自己的飞行输入运动，蓝机由示范或玩家控制。俯视和环视下会绘制双方的实际航迹。双机课程和[模拟对练](previews/liveSetup205.jpg)分开，后者从地图两端入场，可选机型和飞行风格。进阶固定翼在有足够空间时会飞 loop。教学对练默认关闭对手开火。

路面、标线和路肩合成到同一层。查看 800 米高度的[原画面](previews/road-before205.jpg)和[新画面](previews/road-final205.jpg)。固定翼沿用上述平飞上限，浅俯冲可以暂时超出无加力平飞速度。录像读数、假设与验证条件见[教学对照](B站飞行教学对照.md)。

- 点[逐步暂停](previews/byStep205.jpg)，每个示范动作结束后会停在下一步的提示画面。按当前暂停键或点「继续」即可再看下一个动作。再点一次「逐步暂停」恢复连播。
- [实操复盘](previews/fullReview204.jpg)中，实线为本次实操，虚线为示范。竖线是每步的起止位置，两条曲线按步骤对齐。移动鼠标可比较同一步中的读数。点击一行可以只重练这一步。复盘数据只保留在本次练习中。
- 在[听音练习](previews/listen204.jpg)中听六段游戏提示音，每段只出一次。答题后可重听正确答案、对比误选的声音，一轮结束后可集中重听错题。使用游戏音量与本次设置的音频。

共 33 课 199 步，各机型单独编号。课中可点击左上角「课程」重新选择机型和课程。左下角 36 键和鼠标显示实际输入和示范，布局外的键临时显示在数字行，白色是玩家按键，绿色为示范，绿框为当前动作的可用按键。点击「全部键位」查看当前主键和副键。按 C 切换机尾和[座舱](previews/defaultCockpit205.jpg)，V 用于观察。

### 教学操作

1. 先看[示范](previews/default204.jpg)，可切换 0.5、0.75 和 1 倍速，拖动进度条，或在环视模式拖动并滚轮缩放。
2. 点[分步练习](previews/steps205.jpg)，选择困难的一段，飞机会从示范的该步起始姿态开始。每段有具体目标和独立用时。
3. 点击「开始实操」从整课起点接管。Esc 释放鼠标，P 暂停或继续。按画面提示完成所有步骤，目录会保留本机的[通关标记](previews/pass205.jpg)。开启自动回正或改变灵敏度后若示范无法完成，该课程会临时使用基础飞行参数。
4. [双机课程](previews/paired205.jpg)中，点「原理」随时回看讲解，点「下一课」先看新课图解。选课阶段按 Esc 返回上一层。「模拟对练」仅在支持对练的机型中显示。
5. 进入「操控设置 → [键盘＆鼠标](previews/keys204.jpg)」调整绑定。鼠标上下持续滑动可以一直俯仰，默认限速 32°/秒。在「灵敏度」里按机型调至 10–55°/秒。左右默认偏航，单次微调最多 10°。方向键 ↓ 抬头、↑ 压头，Q / E 翻滚，A / D 偏航，S 或左 Ctrl 减速，平飞时空格或 Shift 加力，左 Alt 调平。设置页「视听 → 局内键鼠显示」可将实时键鼠显示也用于普通训练和狗斗。

## 已有功能

- [局内调整](previews/adjust202.jpg)可改变 FOV 和来袭锁定强度。2.0.10 起旋翼机在机身正立、俯仰 ±15° 内按升力键均可爬升。
- [跟随教学](previews/tail202.jpg)与实机使用同一座峡谷，按当前主副键显示动作提示，按键会亮起。路线是预设演示，实际输入可用于观察和按键跟练。拖动视角，滚轮缩放，按住当前后视键向后看。
- [座舱仪表](previews/cockpit202.jpg)使用两侧细刻度，左上小地图显示实际地形。新命中和击杀反馈取自用户录像的混合音轨。
- 来袭设置增加「我全都要」「模拟实战」「模拟实战（无 AA）」三种预设，均可继续单独勾选。

Mac Apple Silicon 版可双击 Airshift.app。使用本地临时签名，未做 Apple 公证。Windows 和 Mac 版都内置 Three.js r187 和 Electron 45.7.0，离线运行。

- [自定义训练](previews/pick.jpg)合并靶场、规避和综合训练。九类来袭、「地载哈气」、「AA 30 机炮」和「镭射」共 12 个选项，默认全选。镭射 AT4 和标枪自动关联镭射。全不选也可打靶，运直无武器。
- [狗斗](previews/duel.jpg)从地图两端相向入场。对手可以轮换，也可固定为小鸟、武直或固定翼。
- [飞行教学](previews/default204.jpg)包括垂直回环、八字切圈和螺旋翻滚。支持拖动视角、缩放、慢放及进度定位。
- 地形和建筑遮挡会中止锁定读条。热诱立即清除告警，5 秒内免锁。同方向的镭射弧合并，多枚来袭增加数量显示。
- [飞行手感校准建议](手感校准建议.md)列出实测差异和下一轮录像清单。

- **操控**　默认鼠标左右偏航，水平微调上限 10°，垂直俯仰只限转速。「飞行手感」可以开关视角自动回正。也可以用 ↑ / ↓ 控制俯仰，A / D 转向，Q / E 横滚。三种鼠标布局见[教学对照](B站飞行教学对照.md)。机头下压时旋翼仍可用 W 提升。各机型有独立速度上限，运直更重，固定翼平飞时的方向键响应更快。
- **视角**　C 切换座舱。按住 V 后视。[固定翼](previews/jet-glance.jpg)和[运直](previews/transport-glance.jpg)在座舱中按住 V 可以独立转头，松开回正。运直视野更窄。
- **模型和场景**　[小鸟侧面](previews/scout-side.jpg)及[四机型同尺度对照](previews/airframe-scale.jpg)。运直含旋翼的横向跨度约为小鸟的 3.2 倍。[峡谷](previews/canyon-high.jpg)增加岩层、岸线、水面、道路、工厂和树木细节。低画质在常用分辨率下提高了画面清晰度。
- **画面反馈**　[命中血条](previews/hit-tag.jpg)和[中键标记](previews/zoom-pin.jpg)同时显示车型、三维距离和剩余血量。坠毁后游戏暂停，查看[死亡记录](previews/debrief.jpg)，点「确认返回战斗」继续。本轮结算可展开往次记录。最后一次伤害只计实际扣掉的耐久。
- **地图**　移除中央补给。每局随机安排道路车、巡逻机、两辆 AA 和六处镭射反光，狗斗对手入场距离与转向也有变化。保留靶场校准车与指定靶距，复位不重抽整张地图。
- **配装与声音**　锁定、线控、雷达各 2 发，反载具 10 发，70 mm 16 发。调整散布、反载具下坠、25 mm 和 30 mm 的游戏节奏，收窄雷达末段判定。热诱生效期间不能新锁定玩家，已经追踪玩家的来袭会短暂偏转再直飞。保留 12 段录音，新增 15 种游戏反馈音效。

## 标记和键位

- 对准车辆或飞机，按鼠标中键或 T [手动标记](previews/pin.jpg)。金色菱形与血量保留 10 秒。再标同一辆取消，改标其他载具会切换。手动标记不改变配装选择或锁定状态。
- [命中后](previews/hit-tag.jpg)自动显示血条 4 秒，连续命中刷新时间。生命值按当前耐久占上限的百分比显示。手动标记与命中显示独立计时，同一载具只画一条。离开视野或被建筑和山体遮挡时隐藏，载具被清除或玩家复位时取消。
- 右键按住滑动可放大观察。独立窗口不加载浏览器手势或扩展。若操作系统装有全局手势工具，也可用 [L 键放大](previews/zoom-pin.jpg)。自定义键位可以在「操控设置 → 键盘＆鼠标」中查看和修改。

## 6.1 试玩

- **实景视野**　驾驶[小鸟](previews/cockpit-scout.jpg)、[武直](previews/cockpit-heavy.jpg)、[运直](previews/cockpit-transport.jpg)或[固定翼](previews/cockpit-jet.jpg)，按 C 切换座舱。载具不显示外框、头顶距离、常驻血条或屏幕边缘定位。准星仍显示本机锁定进度，方向警报与小地图保留。
- **云脊峡谷**　沿[河谷](previews/canyon-high.jpg)向北飞可到达[北湾斜拉桥](previews/bridge-high.jpg)。山腰设有输送带和多级工业台地。桥下留有通道，桥面、桥塔与地形会阻挡飞行，细缆仅作装饰。
- **高威胁目标**　勾选来袭弹种的自定义训练和狗斗中，默认连续存活 45 秒触发一次[标记通报](previews/marked.jpg)。右上角显示 30 秒倒计时，[期间来袭更频繁](previews/marked-live.jpg)。标记结束后重新累计存活时间，坠毁或复位重新计时。大厅「操控设置 → 练习 → 高威胁触发」可改为 15、30、45、60、90 秒或关闭。
- **状态音效**　解除跟随后 0.35 秒关闭该条警报，热诱立即静音。物体保留到碰撞或射程耗尽。普通 AT4 静默，雷达进入末段后才报警。对比[增强后的光点](previews/gold-points.jpg)。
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
- **游戏数值**　反载具火箭弹默认射程 725 米、弹速 500 米/秒。AA 机炮射程 1000 米、弹速 800 米/秒，连续播放约 4.4 秒，散热 3.2 秒。热量和冷却由每辆车独立计时。后两项时序为本作暂定值。

- **外观**　打开[图鉴](previews/trail-guide.jpg)比较九种来袭的侧面和正面。游戏中的[近景](previews/model-flight.jpg)会随动作留下一小段灰白淡烟，迎面时烟痕逐渐变淡。机载火箭弹和导弹使用同一套绘制方式。
- **小鸟空对地**　[配装页](previews/loadout.jpg)显示默认锁定距离 **250 米**。这是机体与目标的三维直线距离。实际锁定距离以当前射程为上限。默认开局离地 400 米，地面目标通常超出锁定距离。可在「操控设置 → 练习」选择较低的起始高度。
- **AA 主炮**　自定义训练的两种副炮配装都有 30 mm 机炮。受击后，右下角会单独显示[机炮来源和扣血量](previews/aa-hit-3.jpg)。机炮开关独立。

## 警报与操控

**看四种提示**　选侦察直升机，在「操控设置 → 练习」选起始离地高度 120 米。进入「自定义训练」选第 2 项，开局按住空格悬停。前 5 秒免锁定。之后可以依次看到以下四个状态。

| 状态框 | 圆环和声音 |
|---|---|
| [黄色 · 镭射锁定](previews/alert-laser.jpg) | 内圈黄弧持续指示镭射方向，读条和挂锁使用不同录音 |
| [黄色 · 导弹锁定中](previews/alert-pending.jpg) | 外圈黄弧逐渐展开，播放预锁定录音 |
| [红色 · 导弹锁定](previews/alert-lock.jpg) | 锁定完成，显示实心点和红弧，切换为锁定完成录音 |
| [红色 · 导弹来袭](previews/alert-live.jpg) | 红弧加粗，出现警示图标并切换到来袭录音 |

镭射来源仍有效时，内圈始终保持黄色。画面只显示当前最紧急的一个状态框。来袭结束后，若仍有镭射挂锁，就恢复黄色「镭射锁定」。机载锁定类配装的准星进度也按黄、红两色切换。

**换声音**　在「操控设置 → 视听 → [警报与音效](previews/alert-clips.jpg)」中可以预听来袭、本机锁定、70 mm 发射声及高威胁语音。选择本地音频可替换对应阶段，每段最长 10 秒、最大 4 MB。文件只在本页内存中处理，刷新后恢复内置录音。

**看模型**　大厅切换[来袭类型](previews/menu-1366.jpg)时，左侧预览会显示该项的斜侧面和正面。打开「操控设置 → 导弹 → 外观图鉴」，点图放大。九种来袭都有侧上方、正面和背面图。进入「自定义训练」就能看到同一套哑光模型。可对比细长外形、翼片数量和位置、窄色带和尾部轮廓。图鉴只展示模型，飞行特效在训练中显示。远处会适当放大，碰撞判定不随显示大小变化。

[图鉴](previews/trail-guide.jpg) · [低画质同场对照](previews/silhouettes.jpg) · [常驻空中单位](previews/air-patrol.jpg) · [狗斗高差](previews/duel-height.jpg)

**看方向**　准星圆环在来袭一侧亮起，同向多发会分层显示。按住 V 后视，亮弧和警报声像随视角翻转。默认隐藏名称和代号。机体受击后可查看来源和耐久变化。

**试热诱**　每局开头 5 秒无法被锁定，复位不会重新计时。按 X 会取消读条，所有已锁定的来袭各自小幅随机偏转一次，随后直飞。接下来 5 秒无法新锁定，仍然会受到碰撞伤害。冷却从按键起算 30 秒。已经发出的对象不会跟着后续换锁转移到新目标。

**选高度**　固定翼默认离地 600 米，其他三种机型默认 400 米。四机型垂直升力基准调高 15%，保留已保存的倍率。手动起始高度优先，选「按机型」即可恢复默认。部分地面单项在高空超出练习距离，可在「操控设置 → 练习 → 起始离地高度」选 120 米再进场。

## 飞行和补给

**直接试补给**　选 F-45A，在「操控设置 → 练习」把起始离地高度设为 350 米。进入靶场训练，保持初始方向平飞，越过地图中心后继续飞到北湾。停留满 0.5 秒补满弹仓。四处补给分别位于北湾、南谷、东部机场和西岭。

[补给点全景](previews/supply.jpg) · [进入范围补给](previews/supply-active.jpg) · [加力过热](previews/boost.jpg)

- **固定翼**　平飞按住左或右 Shift 即可加力，空格仍可用。连续 5 秒过热，冷却 4 秒后恢复。标准难度的单环练习中，加力可触发「加力脱离」。垂直模式松键下沉减缓。「飞行手感」可以按机型分别调整升力、主动下降率、松键下坠。
- **巡逻与狗斗**　小鸟、武直、运直、固定翼的巡逻离地高度分别为 200、410、450、600 米。狗斗按机型高度入场，转弯中会有起伏。空中来袭练习有常驻的武直和固定翼，警报消失后仍能看到它们。
- **武直与配装**　反载具火箭弹的游戏速度提高、下坠减小。线控跟随准星更快，切走时保持切换瞬间的方向，切回后继续跟随，可反复切换。「操控设置 → 导弹 → 外观图鉴」可放大对照 9 类来袭、5 类地面载具与 11 种机载配装。
- **耐久**　G 快修在 2 秒内持续回复最多 35 点，冷却 20 秒。补给点半径 105 米，中心离地 350 米。四处共用 30 秒冷却，受击只会暂停补给回血 3 秒。补给不重置热量及技能冷却。

## 自定义训练与配装

- **地面车辆**　选择「自定义训练 → 来袭设置 → 全选」。15 辆普通车辆错峰出发，随后随机行驶、掉头和停车。普通车只在距飞机 400 米以内且仰角不超过 30° 时开火，AA 沿用 80° 和自己的距离限制。两辆 LAV-AA 各自停在固定位置，清除后约 20 秒在远处补位。每次入场独立抽取副炮，双发占 75%，雷达占 25%。单项练习按所选题目固定配装。打开[练习设置](previews/ground-settings.jpg)可调整 AA 准度和移动靶速度。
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

在「自定义训练」中可多选九类来袭。G 快修，X 热诱，Mac 上按 delete（退格）返回起点。镭射持续显示黄色内弧，导弹锁定和来袭使用各自的红色外弧。普通 AT4 动画加快约 10%，依旧静默。标枪在普通转向时会继续跟随。擦身而过的模型继续飞行，碰撞或飞完射程才结算。

[本次游戏资料与暂定值](来袭练习与版本对照.md) · [锁定画面](previews/alert-lock.jpg) · [双发](previews/alert-pair.jpg) · [热诱](previews/alert-flare.jpg)

## 飞行手感

小鸟选「操控设置 → 飞行手感 → 教学 · 鼠标偏航」可体验新版。鼠标前推抬头，左右偏航，横滚按键采用约 145% 的估算值。想只改横滚，可单独切换「小鸟键盘横滚」。默认保留经典操纵杆。

按住 Option / Alt 调平并保留升降，按住 V 后视，C 切换座舱。运直和固定翼按 Z 切换模式。第一人称三轴可以分别调节。详见 [B 站公开教学对照和时间点](B站飞行教学对照.md)。

[教学预设](previews/tutorial.jpg) · [后视](previews/rear.jpg) · [固定翼平飞](previews/jet-cruise.jpg) · [运直平飞](previews/transport-cruise.jpg)

</details>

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
python3 desktop/package_windows.py .work/electron-v45.7.0-win32-x64.zip ../Airshift-v2.1.3-Windows-x64.zip
```

### 生成 Mac 应用

在 Apple Silicon Mac 上准备 [Electron 45.7.0 官方运行包](https://github.com/electron/electron/releases/download/v45.7.0/electron-v45.7.0-darwin-arm64.zip)。输出位置应为空，脚本会校验上游压缩包、构建图标并进行本机临时签名。

```sh
bash desktop/package_mac.sh .work/electron-v45.7.0-darwin-arm64.zip ../Airshift.app
codesign --verify --deep --strict ../Airshift.app
ditto -c -k --sequesterRsrc --keepParent ../Airshift.app ../Airshift-v2.1.3-macOS-arm64.zip
```

### 开发预览

修改源码后运行 `npm run build`，再刷新游戏。构建会更新 airshift.js 和 Airshift.html。若需要开发时自动编译，可执行以下命令预览 index.html。

```sh
./node_modules/.bin/esbuild src/entry.js --bundle --loader:=text --loader:.md=text --outfile=airshift.js --servedir=. --serve=127.0.0.1:8000
```

| 要修改的内容 | 入口 |
|---|---|
| 机型限高、配装、数值与来源标记 | src/tuning.js |
| 弹仓与过热 | src/magazine.js |
| 机载与来袭模型、曳光 | src/projectile-models.js、src/trail-styles.js、src/flight-fx.js、src/vapour.js |
| 常驻空中单位、空中补给点 | src/air-patrol.js、src/supply.js、src/supply-models.js |
| 地面单位、停车与移动 | src/stage.js、src/patrol.js、src/source-models.js、src/units.js |
| 游戏状态、视角、行程与计分 | src/flight.js、src/jet-motion.js、src/course-length.js、src/scoring.js |
| 狗斗、地形、手感与本地外观 | src/duel.js、src/region.js、src/feel.js、src/local-model.js |
| 来袭动画、机体判定与警报 | src/arcade.js、src/alert-state.js、src/alert-hud.js、src/audio.js、src/alert-clips.js |
| 大厅与配装 | index.html、style.css、src/hangar.js、src/loadout.js |
| 录屏清单和三项模拟值 | 实测录屏清单.md、src/capture.js、src/fit.js |
| 受击明细与返回战斗 | src/debrief.js、src/flight.js、src/main.js |
| 标记与临时血条 | src/vehicle-tags.js、src/bindings.js、src/hud.js |
| 桌面版 | desktop/main.cjs、desktop/package_mac.sh、desktop/package_windows.py |
| 录屏读数、回放、试飞和复盘 | assets/motion/flight206.json、src/flight-comparison.js、src/compare-panel.js、src/follow.js、src/follow-view.js |
| 海崖矿区、路网与场景 | src/coast.js、src/coast-scene.js、src/valley.js |
| 小地图、姿态梯、状态条 | src/chart.js、src/instruments.js、src/flight-deck.js |
| 告警、命中反馈 | src/warning-ring.js、src/contact-fx.js、src/contact-readout.js |
| 机型课程、分步实操和键显 | src/school.js、src/syllabus.js、src/lesson.js、src/key-display.js |
| 渲染与仪表 | src/world.js、src/valley.js、src/airframes.js、src/targets.js、src/hud.js |
| 存档、键位、设置 | src/main.js、src/bindings.js、src/motion-keys.js、src/settings.js |

## 验证

- `shasum -a 256 -c SHA256SUMS.txt` 在仓库根目录检查源码及资源文件。发行页同名文件只校验 Windows ZIP，编辑或重新打包后校验值可能变化。
- `npm run measure` 检查历史标注、四机型模拟值，以及本轮三种机型的回放。复查固定翼悬停用 `node qa/hover-reference.mjs`，复查其他录屏用 `node qa/capture-reference.mjs`。
- 可选的桌面和触屏模拟测试使用 Playwright。以下命令以 Mac 上的 Microsoft Edge 为例，已安装 Chrome 时可改用 `CHANNEL=chrome`。截图只写入 .work。

```sh
npm install --prefix .work --no-save playwright@1.66.0
export NODE_PATH="$PWD/.work/node_modules" CHANNEL=msedge
node qa/notice-layout.cjs
node qa/desktop214.cjs
node qa/quick-tune.cjs
```

[Windows 发行测试](.github/workflows/windows-player.yml)由仓库成员手动运行。它从发行页下载当前版本的 ZIP，按 `desktop/windows.sha256` 验证，完整解压后启动 Airshift.exe，测试首次确认、大厅、WebGL 起飞、座舱键、暂停和返回。每次重新打包都要更新校验值。

<details>
<summary>历史版本的测试用法。旧脚本没有适配首次须知，请在相应旧版中运行。</summary>

```sh
node qa/course209.cjs
node qa/experience206.cjs
node qa/follow206.cjs
node qa/desktop206.cjs
node qa/layout206.cjs
node qa/glint207.cjs
node qa/coast-view.cjs sector port combo supply
node qa/coast-altitude.cjs
node qa/supply-view.cjs
node qa/airspeed-204.cjs
node qa/arrival-menu.cjs
node qa/lesson-view.cjs
```

前三个窗口测试支持环境变量 `AIRSHIFT_ELECTRON`。设为应用里的 `Airshift.app/Contents/MacOS/Electron` 绝对路径后，会使用独立临时存档测试 Mac 应用。设置该变量后可用 `node qa/camera207.cjs` 检查回正、暂停与保存。运行 `node qa/desktop213.cjs` 可检查两组 04 键位及鼠标倍率对照。运行 `node qa/desktop212.cjs` 可检查键位切换、教学和重启后的存档。运行 `node qa/desktop211.cjs` 可检查协同开关、手柄设置和模拟重连。另可运行 `node qa/restart206.cjs` 检查冷启动后的存档。运行 `node qa/render206.cjs` 和 `node qa/view-change206.cjs` 记录实际窗口及切换视角时的帧间隔。

载具网格、贴图已烘焙到仓库。常规构建无需原始模型目录。要更新这批外观，可参考[导入工具说明](tools/README.md)。

修改来袭模型后，可用上面的 Playwright 环境重新生成大厅的双视图和设置页图鉴。两张图片都嵌入离线 HTML。

```sh
node qa/trail-view.cjs
cp ".work/$CHANNEL-arrival-views.png" assets/arrival-views.png
cp ".work/$CHANNEL-trail-guide.jpg" previews/trail-guide.jpg
npm run build
node qa/arrival-menu.cjs
```

</details>
