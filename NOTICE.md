# Airshift 许可与素材说明

作者 GitHub [@Ts1ngyun](https://github.com/Ts1ngyun) · [游玩须知与免责声明](DISCLAIMER.md)

本项目独立开发。仓库可见性和获取程序的方式不改变以下许可范围。权利人如有疑问，请通过作者主页所列联系方式或仓库 Issues 提供涉及的文件、权利说明与联系渠道，请勿提交个人证件或密钥。

## 自有代码

Airshift 自有源代码及对应的开发文档使用 [MIT 许可证](LICENSE)。这包括原创游戏逻辑、界面、程序化渲染及音效代码、桌面入口、构建工具和测试代码。保留版权及许可声明后，可以使用、修改、分发和商业使用这些代码。项目作者将本项目用于非商业练习和交流。

## 素材和数据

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
- `assets/audio/samples.js`、`contacts.js` 和 `flight-clips.js` 包含项目方提供的游戏录像中的短录音。2.0.6 从两批对局录屏中更新了六段。取样时间和处理方法见[音频来源](assets/audio/README.md)。
- `assets/debrief/aaqu.jpg`、`assets/debrief/ddlx.png` 是项目方提供的结算配图。相关图像及其内含内容按原权利关系使用。
- `assets/motion/flight206.json` 只包含从项目方录屏中标注的飞行读数与游戏动作时段。录像、键鼠画面和录屏衍生数据不在自有代码许可内。发行包未附整段录像。
- `src/scoring.js` 中引用的游戏数据及文档中的相关数据表按来源单独处理。Airshift 自有计算代码、练习规则和展示逻辑按 MIT 授权。见[数据来源](数据与靶标.md)。
- 封面、图标、截图、图鉴、试听文件和其他非代码媒体未随代码授权。游戏名称、标识和商标归相应权利人所有。本项目为独立练习项目。
- 上述边界同样适用于离线 HTML、打包后的 JavaScript 和 macOS 与 Windows 程序中嵌入的内容。代码许可本身不授予完整游戏包的商业发行权。

## 第三方软件

| 组件 | 用途 | 原许可及声明 |
|---|---|---|
| Three.js 0.187.0 | 场景渲染，随离线游戏打包 | [MIT](assets/THREE-LICENSE.txt) |
| fflate 0.8.3 | 通过 Three.js 示例库打包，用于解压载具数据 | [MIT](LICENSES/fflate.txt) |
| Electron 45.7.0 | macOS 与 Windows 桌面运行环境 | [MIT](LICENSES/Electron.txt)，桌面包保留上游 LICENSE 和 LICENSES.chromium.html |
| [Delta Force Vehicle Viewer](https://github.com/Minecraforever/delta-force-vehicle-viewer/tree/a61dbb094192a2892a950ecb82ddc4344488278d) | 转换参考与游戏数据来源 | [上游声明](LICENSES/Delta-Force-Vehicle-Viewer.txt)，MIT 仅涵盖上游代码，排除 docs 内的模型、纹理和数据 |
| esbuild 0.25.11 | 构建工具 | [MIT](LICENSES/esbuild.txt) |
| meshoptimizer 0.25.0 | 可选网格转换工具 | [MIT](LICENSES/meshoptimizer.txt) |
| texture2ddecoder-wasm 1.2.6 | 可选纹理解码工具 | [MIT 及编解码器声明](LICENSES/texture2ddecoder-wasm.txt) |
| [ww2ogg-ts 0.2.0](https://www.npmjs.com/package/ww2ogg-ts) | 离线转换工具，未随播放器分发 | BSD-3-Clause |
| [@wasm-audio-decoders/ogg-vorbis 0.1.20](https://www.npmjs.com/package/@wasm-audio-decoders/ogg-vorbis) | 离线音频解码工具，未随播放器分发 | MIT，所含组件按上游许可 |
| sharp 0.35.5 | 可选贴图转换工具 | [Apache-2.0](LICENSES/sharp.txt) |

源码包不包含 node_modules。依赖版本和间接依赖记录在根目录及 tools 下的锁文件中。单独分发依赖或运行环境时，需保留其适用的第三方声明。Windows 包内的许可文件位于 Airshift-Licenses 目录，macOS 包内位于 Airshift.app/Contents/Resources/licenses。

## Scope in English

The MIT license in this repository applies to original Airshift code and its accompanying development documentation. It does not grant rights to models, textures, recordings, third-party game data, branding or other media, including copies embedded in bundled builds. Third-party software retains its own terms. No rights to third-party assets are sublicensed by the Airshift code license.
