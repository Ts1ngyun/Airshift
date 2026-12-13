# Airshift 许可与素材说明

## 自有代码

Airshift 自有源代码及对应的开发文档使用 [MIT 许可证](LICENSE)。这包括原创游戏逻辑、界面、程序化渲染及音效代码、桌面入口、构建工具和测试代码。保留版权及许可声明后，可以使用、修改、分发和商业使用这些代码。项目作者将本项目用于非商业练习和交流。

## 素材和数据

以下内容不在 Airshift 的 MIT 授权范围内。其权利归各自权利人所有。使用、修改、提取、再分发或商业利用这些内容时，请核对各自的许可和授权范围。项目方获得的素材授权不会通过本代码许可自动转授。

- `assets/fleet.json` 中的载具模型和纹理来自项目方提供的 Delta Force Vehicle Viewer 本地资源。转换、合并或简化后的第三方素材仍受原有权利约束。
- `assets/audio/samples.js` 包含从项目方提供的 11 段视频中截取的 12 段游戏原声。详见[音频来源](assets/audio/README.md)。
- `src/scoring.js` 中引用的游戏数据及文档中的相关数据表按来源单独处理。Airshift 自有计算代码、练习规则和展示逻辑按 MIT 授权。见[数据来源](数据与靶标.md)。
- 封面、图标、截图、图鉴、试听文件和其他非代码媒体未随代码授权。游戏名称、标识和商标归相应权利人所有。本项目为独立练习项目。
- 上述边界同样适用于离线 HTML、打包后的 JavaScript 和 Windows 程序中嵌入的内容。代码许可本身不授予完整游戏包的商业发行权。

## 第三方软件

| 组件 | 用途 | 原许可及声明 |
|---|---|---|
| Three.js 0.180.0 | 场景渲染，随离线游戏打包 | [MIT](assets/THREE-LICENSE.txt) |
| Electron 45.7.0 | Windows 桌面运行环境 | [MIT](LICENSES/Electron.txt)，Windows 包保留上游 LICENSE 和 LICENSES.chromium.html |
| [Delta Force Vehicle Viewer](https://github.com/Minecraforever/delta-force-vehicle-viewer/tree/a61dbb094192a2892a950ecb82ddc4344488278d) | 转换参考与游戏数据来源 | [上游声明](LICENSES/Delta-Force-Vehicle-Viewer.txt)，MIT 仅涵盖上游代码，排除 docs 内的模型、纹理和数据 |
| esbuild 0.25.11 | 构建工具 | [MIT](LICENSES/esbuild.txt) |
| meshoptimizer 0.25.0 | 可选网格转换工具 | [MIT](LICENSES/meshoptimizer.txt) |
| sharp 0.35.5 | 可选贴图转换工具 | [Apache-2.0](LICENSES/sharp.txt) |

源码包不包含 node_modules。依赖版本和间接依赖记录在根目录及 tools 下的锁文件中。单独分发依赖或运行环境时，需保留其适用的第三方声明。Windows 包内的许可文件位于 Airshift-Licenses 目录。

## Scope in English

The MIT license in this repository applies to original Airshift code and its accompanying development documentation. It does not grant rights to models, textures, recordings, third-party game data, branding or other media, including copies embedded in bundled builds. Third-party software retains its own terms. No rights to third-party assets are sublicensed by the Airshift code license.
