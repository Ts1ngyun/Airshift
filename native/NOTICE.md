# Airshift 许可与素材说明

作者 GitHub [@Ts1ngyun](https://github.com/Ts1ngyun) · [游玩须知与免责声明](DISCLAIMER.md)

本项目独立开发。仓库可见性和获取程序的方式不改变以下许可范围。权利人如有疑问，请通过作者主页所列联系方式或仓库 Issues 提供涉及的文件、权利说明与联系渠道，请勿提交个人证件或密钥。

## 自有代码

Airshift 自有源代码及对应的开发文档使用 [MIT 许可证](LICENSE)。这包括原创游戏逻辑、界面、程序化渲染及音效代码、桌面入口、构建工具和测试代码。保留版权及许可声明后，可以使用、修改、分发和商业使用这些代码。项目作者将本项目用于非商业练习和交流。

## 掠空 0.2.16 与工坊

| 内容 | 来源及许可 |
|---|---|
| 模拟器、AI 决策、绘制、读写和工坊服务的自有源代码 | 按 MIT 使用。MIT 允许商业使用这些代码。它不授予商业发行包含第三方素材的整包的权利。 |
| 作者有权许可的原创调校汇编、拟合曲线的表达、练习部署配置 | [Airshift 非商业资源许可 1.0](LICENSES/Airshift-NC.md)。包括练习出生点、巡逻路线及目标编排。未经另行许可禁止商用。这是一份单独的资源许可。 |
| 飞机、车辆、空投模型、场景模型、部分贴图、录音及原始游戏表 | 来源包括《三角洲行动》，由项目方提供或根据所提供的素材转换、简化。原始内容归相应权利人。模型转换、压缩、加密、收录或署名均不代表权利转让。 |
| 攀升与航天基地工坊包 | 地图经过裁切、简化、重新布置及训练适配。项目方仅许可自己有权许可的部署配置。地形、建筑、材质、模型、贴图、名称与标识的权利分开处理。请勿将整包用于商业用途。 |
| 机库原型、字标与可选中文文案 | 界面基于项目方提供的 Gemini 原型适配，极其猫中文基于项目方提交的改稿。新增界面有相应补写。自有实现代码按 MIT 提供。标识、文案和画面中的第三方内容须分别确认使用权。 |
| 社区地图与涂装 | 按各项声明和许可处理。上传者对内容和授权负责。收录不构成对来源或安全的保证。 |

### 练习参数和原始数据的区别

在项目方提供的运行表和相同版本核查资料中能核对 259 条曲线、753 个节点、108 个标量与开关。按各机型分别计数，含共用项。样本输入下，167 条曲线影响机身，73 条只影响镜头，另有 19 条未观察到差异。此项统计沿用 0.2.14 的核验，本次四份运行表未改数值。

部分射程、锁定或探测距离、发射速度、机型差异和转向字段可对照所提供的游戏数据。字段存在不能证明运行时的完整用法。导弹追击、飞行力合成、转向系数的解释、输入顺序、镜头、AI 判断与训练反馈由练习器实现。固定翼速度边界也使用了玩家观察。未取得或验证原游戏的完整追击和飞行函数，无法保证与任何正式服版本逐帧一致。

单项事实、数值、原理和独立测量不因项目收录而取得独占权。新的资源许可不追溯改变既有许可。原版素材、原表和他人作品均不转为 MIT 或 Airshift-NC。项目独立制作，未获官方背书。

### 联网与资源封装

训练、切换语言、本地编辑和导出不需要网络。玩家主动刷新、下载、更新、打开网页或发布时，才会连接 GitHub 或其分发服务。可在网页自行上传。选择本机 GitHub CLI 时，游戏使用已登录的客户端核对账号及仓库，确认后只向本人的公开作品仓库上传作品和清单，先存为草稿。公开版本需要再次确认，向工坊提交审核还需在网页操作。游戏不接收 GitHub 令牌。工坊只安装数据，不执行投稿者提供的代码。

Mac 试飞版启动时解封四份运行表，地图在安装时验证签名并解封。应用必须能读取内容，安装目录会保存可直接访问的地图缓存。静态加密不能防止终端用户提取，不能隐藏旧版本、公开历史或源码中已有的常量。目录签名只证明文件与发布记录一致，不保证投稿的权属或质量。

**侵权反馈及下架申请** 请通过 [Issues](https://github.com/Ts1ngyun/Airshift/issues) 或 [作者主页](https://github.com/Ts1ngyun) 提供作品编号、版本、链接和权属线索。经核实后将采取必要措施，包括停止分发、下架或删除。公开反馈不要附证件、密钥或个人资料。上传者和下载者应自行确认各自的权利范围。请阅读[完整免责声明](DISCLAIMER.md)。

## 素材和数据

- 0.2.12 沿用 0.2.11 的模型、地图、声音和装备数据。本轮新增的狗斗决策、控热判断、自然恢复速度、课程判据和观察机位属于 Airshift 自有模拟逻辑。正反舵等教学未经人工核验。录像与统计来自本练习器的离线测试，不能证明原游戏的实现方式或真人对局结果。
- 行为切换和开火控制参考了 [Portal 社区文档](https://github.com/Synthetic-Virus/bf6-portal-sdk-docs/tree/main/docs/api) 的概念，航迹纠偏参考了 [Dogfight Sandbox](https://github.com/harfang3d/dogfight-sandbox-hg2) 的设计思路。本次未复制这两个项目的源码或素材，也没有使用其运行时。

- 0.2.11 继续使用项目方提供的模型、地图和声音。AA 逐发开火声的取样位置和适用范围见[声音记录](LICENSES/Audio-Sources.md)。两个地图包的数据与 0.2.10 一致。
- 飞行课程未经人工核验。空中相撞伤害、AI 操纵策略、线控失去引导后的状态、射手部署与接管时机属于练习软件的模拟规则。飞机的辅助瞄准只读取本练习内的模拟载具状态。

- 0.2.10 的航天基地近景使用项目方提供的 Airshift-SpaceCenter-Textures-20261230 贴图和材质补件，配合已提供的 Airshift-SpaceCenter-HD-20261230 几何与材质参数。经转换的贴图、合并图和相应地图包仍受原素材权利约束，不适用项目代码的 MIT 许可。缺少对应数据的表面保留替代材质。
- 德穆兰的画面分析仅处理本应用自身绘制的模拟场景，不采集桌面或其他程序的画面。德穆兰 Pro 和接管使用本练习器的内部模拟状态。三者仅供单机训练，估距、预判和模拟行为可能有误差。

- 0.2.9 将攀升及航天基地拆为两份单独的地图 ZIP。地图及其二次处理资源不按项目代码的 MIT 许可发布。航天基地近景使用项目方另行提供的 Airshift-SpaceCenter-HD-20261230 模型和材质参数，缺少原始纹理时使用分区替代材质。地图中的车辆部署与训练路线仅用于本地模拟。原有座舱仪表图不随程序分发。
- 地图导入器在 macOS 使用系统的 zlib 和 CommonCrypto，导入和校验均离线进行。zlib 许可见 LICENSES/zlib-LICENSE.txt。

- 两张训练地图使用项目方提供的 Iceland 与 SpaceCenter 关卡、地形、网格及纹理导出。相关 .airmap、.hdmesh、.hdtex、地图图片、场景截图及衍生资料遵循各自的权利范围。自制连接件、替代材质、简化碰撞、巡逻路线和空投训练规则由 Airshift 配置。高模只覆盖已有细节，未还原整套原版关卡。
- 空投模型使用项目方提供的 936 相关素材，闭合尾舱门使用已有运输直升机模型。命中、击败、射击和爆炸原声来自提供的音效文件。音频对应与代用见[声音记录](LICENSES/Audio-Sources.md)。这些模型和音频的转换、裁切或混音不改变原有许可。
- Mac 地图工坊使用 ufbx 读取静态 FBX，随附 [ufbx 许可](LICENSES/ufbx-LICENSE.txt)。涂装和个人地图保存在本机。导入者须确认自己对所使用、导出和分享的内容具有相应权利。内置预设的公司标识或商标不表示合作或赞助。

- 0.2.7 的武器距离字段来自项目方提供的已导出数据。距离子集、原表编号、报告中的来源字段及相应转换结果仍受原有权利约束。原客户端未单列的 AA 雷达末段距离取自同武器制导表，使用范围见[数据说明](LICENSES/Training-Data.md)。

- 0.2.7 的趣味挑战、射手造型生成代码、计分、告警分组和界面布局由 Airshift 实现。射手人数、轮射节奏、关卡路线及通关条件供离线练习。Content/Flight/Textures 下 Deck 系列 是用本工程渲染器和项目已有素材生成的预览图，仍受底层模型和纹理的授权范围约束。演示仅含本项目运行时画面和音效。

- 0.2.7 在已有素材上生成的光照可见性文件、训练用弹体外观与实机演示仍须遵守底层素材的使用范围。导弹外装、接触代理、反弹系数与粒子是练习软件的表现设计，请勿当作其他游戏的原始资产、实测常数或真实装备资料。

- 掠空 0.2.7 的飞行数据、声音、驾驶舱与载具贴图来自项目方提供的资料和 0.2.2 工程。结算插图 `aaqu.jpg`、`ddlx.png` 来自项目方此前提供的 2.1.3 交接素材。这些素材、转换文件与相关标识均不随 MIT 许可转授。下文保留来源记录，其中的早期文件名可能与当前工程的 `Content/Flight` 布局不同。
- 本版按项目方提供的 MH6 座位蓝图、LittleBird 预览骨架和驾驶舱模型调整左座。弹体网格、配色、武器与散布字段、模型挂点和飞行曲线沿用项目方提供的导出资料。使用范围和估算项见[数据来源](LICENSES/Training-Data.md)。这些素材及其衍生数据均不随 MIT 许可转授。
- 此前的 Windows 虚幻引擎工程依赖 Unreal Engine 5.9，适用 Epic 的引擎许可及随包声明。macOS 试飞版本使用系统提供的 Metal、AppKit、AudioToolbox 等框架。Apple、Epic 及原游戏相关权利人均未对本练习软件作出背书。


- 2.1.3 的 `assets/seats213.json`、`assets/rounds213.json`、`tools/seat-regions.json` 和 `assets/audio/alerts213.json` 来自项目方提供的两批补件。座舱、贴图、图集区域、弹体、声音和键位表数据由各自权利人保留权利，相关素材及衍生资源不随 MIT 许可转授。转换和估算范围见《2.1.3 双端更新》。

- `assets/cabins.json` 收录项目方提供的第 64 包小鸟、鱼鹰第一人称网格及鱼鹰屏幕贴图。小鸟沿用配套 Viewer 两张驾驶舱贴图。鱼鹰的座舱照明、数字和运行状态由 Airshift 实现。
- `assets/finishes.json` 源自项目方提供的 F35N 内外表面 NCE、MRA 纹理。通道换算、强度与光照为本项目的近似处理。
- `assets/motion/client212.json` 源自项目方的 Flight 16、第 64 包、97 项补件、81 文件批次及既有伤害对照。上述素材、数值、图像及衍生资源均不在 MIT 许可内。详见《2.1.2 资料合并》。

- `assets/motion/client210.json` 来自项目方提供的 97 项补件和先前几批可读导出，仅包含练习用的武器、弹体、驾驶位技能和旋翼曲线。原始与筛选后的数值均不在 MIT 授权内。锁定进度、制导和技能计时的解释见《2.1.0 数据对照》。
- `assets/f35n.json` 包含项目方提供的固定翼机体、喷口、座舱网格和两张转换后的基础色贴图，相关素材及其衍生内容不在 MIT 授权内。玻璃效果、舵面动作、座舱仪表和渲染逻辑由 Airshift 实现。桌面包不含原始导出文件。

- `assets/motion/rotor64.json` 是从项目方提供的第 64 包可读 JSON 和 CSV 中选取的 MH6、AH64、玩家版 QXY35 静态曲线和参数。原表和筛选后的数据不在自有代码 MIT 许可范围内。单位映射、录屏校准与飞行计算由 Airshift 实现。发行包不含原始蓝图和完整资源目录。

- `assets/motion/jet-cruise16.json` 收录项目方提供的 Airshift-Flight-16-Data.zip 中 F-45A 的静态曲线及配置，`src/jet-reference.js` 中的样本来自项目方提供的 01-39-07 录像。上述数据不随自有代码的 MIT 许可授权。巡航响应算法是本项目针对输入与回放设计的近似模型。

- Windows 04 A、B 和灵敏度对照参考项目方提供的 Airshift-Flight-04.zip 和 Airshift-Flight-04(1).zip。A 沿用第 02 批主映射。assets/motion/flight04.json 仅包含筛选后的静态配置记录、数量和来源摘要，不在自有代码许可范围内。两份资料未确认出厂预设与生效槽。没有将原始配置、资源目录或包体放入游戏。
- 飞行手柄按键和轴分配参考项目方提供的 `DF-Motion-Data.zip` 中的独立输入映射。包内未附原表、蓝图对象或客户端文件。死区、输入合并与键鼠响应由 Airshift 实现。

以下内容不在 Airshift 的 MIT 授权范围内。其权利归各自权利人所有。使用、修改、提取、再分发或商业利用这些内容时，请核对各自的许可和授权范围。项目方获得的素材授权不会通过本代码许可自动转授。

- `assets/fleet.json` 中的载具模型和纹理来自项目方提供的 Delta Force Vehicle Viewer 本地资源。转换、合并或简化后的第三方素材仍受原有权利约束。
- `assets/audio/samples.js`、`contacts.js` 和 `flight-clips.js` 包含项目方提供的游戏录像中的短录音。2.0.6 从两批对局录屏中更新了六段。取样时间和处理方法见[音频来源](LICENSES/Audio-Sources.md)。
- `assets/debrief/aaqu.jpg`、`assets/debrief/ddlx.png` 是项目方提供的结算配图。相关图像及其内含内容按原权利关系使用。
- `assets/motion/flight206.json` 只包含从项目方录屏中标注的飞行读数与游戏动作时段。录像、键鼠画面和录屏衍生数据不在自有代码许可内。发行包未附整段录像。
- `src/scoring.js` 中引用的游戏数据及文档中的相关数据表按来源单独处理。Airshift 自有计算代码、练习规则和展示逻辑按 MIT 授权。见[数据来源](LICENSES/Training-Data.md)。
- 封面、图标、截图、图鉴、试听文件和其他非代码媒体未随代码授权。游戏名称、标识和商标归相应权利人所有。本项目为独立练习项目。
- 上述边界同样适用于离线 HTML、打包后的 JavaScript 和 macOS 与 Windows 程序中嵌入的内容。代码许可本身不授予完整游戏包的商业发行权。

## 第三方软件

下表记录项目沿用的转换工具、数据来源和早期网页版本的依赖。当前 0.2.16 Mac 试飞版使用系统 Metal、WebKit 和 CryptoKit 框架，无需安装 Node.js、Electron 或 Three.js。Windows x64 候选版使用 Direct3D 11 和 WebView2，正在等待真机验收。详见 [Windows 组件及许可](Tools/WinPlayer/Windows-Notice.md)。

| 组件 | 用途 | 原许可及声明 |
|---|---|---|
| [nlohmann/json](https://github.com/nlohmann/json) | 读取工坊目录和地图部署 | [MIT](LICENSES/nlohmann-json-LICENSE.txt) |
| [ufbx](https://github.com/ufbx/ufbx) | Mac 地图编辑器读取静态模型 | [许可证](LICENSES/ufbx-LICENSE.txt) |
| Three.js 0.187.0 | 早期网页版本的渲染库 | [MIT](assets/THREE-LICENSE.txt) |
| fflate 0.8.3 | 通过 Three.js 示例库打包，用于解压载具数据 | [MIT](LICENSES/fflate.txt) |
| Electron 45.7.0 | 早期桌面运行环境 | [MIT](LICENSES/Electron.txt) |
| [Delta Force Vehicle Viewer](https://github.com/Minecraforever/delta-force-vehicle-viewer/tree/a61dbb094192a2892a950ecb82ddc4344488278d) | 转换参考与游戏数据来源 | [上游声明](LICENSES/Delta-Force-Vehicle-Viewer.txt)，MIT 仅涵盖上游代码，排除 docs 内的模型、纹理和数据 |
| esbuild 0.25.11 | 构建工具 | [MIT](LICENSES/esbuild.txt) |
| meshoptimizer 0.25.0 | 可选网格转换工具 | [MIT](LICENSES/meshoptimizer.txt) |
| texture2ddecoder-wasm 1.2.6 | 可选纹理解码工具 | [MIT 及编解码器声明](LICENSES/texture2ddecoder-wasm.txt) |
| [ww2ogg-ts 0.2.0](https://www.npmjs.com/package/ww2ogg-ts) | 离线转换工具，未随播放器分发 | BSD-3-Clause |
| [@wasm-audio-decoders/ogg-vorbis 0.1.20](https://www.npmjs.com/package/@wasm-audio-decoders/ogg-vorbis) | 离线音频解码工具，未随播放器分发 | MIT，所含组件按上游许可 |
| sharp 0.35.5 | 可选贴图转换工具 | [Apache-2.0](LICENSES/sharp.txt) |

当前源码包和试飞版均不附 node_modules。单独分发依赖或运行环境时，需保留相应的第三方声明。0.2.11 的声明文件随 LICENSE、NOTICE.md、DISCLAIMER.md、LICENSES 和 assets/THREE-LICENSE.txt 一并提供。使用虚幻引擎封包时还需保留引擎附带的 NOTICES.txt。Windows 独立桌面版不包含 Unreal Engine。macOS 试飞应用中的副本位于 Airshift.app/Contents/Resources。

## Scope in English

The MIT license in this repository applies to original Airshift code and its accompanying development documentation. It does not grant rights to models, textures, recordings, third-party game data, branding or other media, including copies embedded in bundled builds. Third-party software retains its own terms. No rights to third-party assets are sublicensed by the Airshift code license.
