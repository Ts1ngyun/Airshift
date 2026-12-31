# 掠空 0.2.16 · Windows x64 桌面端

**Windows 版处于真机验收阶段。** 目前公开的 0.2.16 下载是 [Mac 试飞版](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)。仓库根目录同时保留了旧的 Three.js 和 Electron 版本，两条版本线的运行环境和存档彼此独立。

## 运行结构

- [Player.cpp](Player.cpp) 负责窗口、原始鼠标输入、键鼠、XInput、音频和存档。桌面端运行共享的 [C++20 模拟核心](../../Source/Airshift/Sim)。项目保留了 UE 工程与适配接口，当前独立运行包不包含 Unreal Engine。
- [Renderer.h](Renderer.h) 负责 Direct3D 11 场景，着色器在构建时编译为 Shader Model 5.0。HUD 使用 Direct2D 与 DirectWrite。机库和训练看到的载具均由本机绘制。
- [Deck.h](Deck.h) 用 WebView2 加载随包界面。仅接受本地页面的消息，浏览工坊和下载无需 GitHub 账户。缺少 WebView2 Runtime 时可从原生菜单进入训练。使用 `--native-menu` 可诊断机库问题。
- [Studio.h](Studio.h) 和 [ModelIO.h](ModelIO.h) 提供涂装、地图部署、静态模型导入和项目读写。第三方预设仅导出个人部署。地图文件使用 AIRMAP01，涂装使用 Airshift Paint 的二进制属性表。参阅[工坊操作](Workshop-Windows.md)。
- [Optic.inl](Optic.inl) 只取本程序自己的场景色彩。德穆兰在宽视野下额外绘制准星附近的高密度区域，GPU 忙时跳过读回。德穆兰 Pro 与接管模式使用练习器内部的模拟状态。两者都不接入外部游戏。

## 验收范围

已完成交叉编译、图形程序编译、读写样例、编辑器页面的本地模拟、安装包静态解包、签名及免安装 ZIP 逐文件比对。仍需在 Windows 上实际运行，确认启动、输入、音频、机库、画面、回放、工坊、帧率和卸载。详细步骤见[真机验收提示词](TEST-WINDOWS.md)。

主程序是 AMD64。安装器采用 NSIS 的 Unicode 引导程序，在 x64 Windows 上安装 64 位游戏。按当前用户安装，不写入系统信任库。安装版和 ZIP 版共用 `%LOCALAPPDATA%\Airshift\Native-0216`，卸载游戏保留用户内容。验收构建采用 Ts1ngyun 自签名和时间戳。系统可能显示未知发布者。请核对发行来源与摘要，保留 Windows 安全设置。

## 数据格式回归

在 macOS 上安装 Xcode 命令行工具和 Python 3.10 或更新版本。从本目录运行以下命令，可使用临时文件测试地图和涂装的跨端格式。可选的 `--blender` 参数指向本机 Blender 可执行文件，用于生成额外的 FBX 样例。

```sh
python3 -B check_exchange.py
```

检查涵盖静态网格、底色图、路线、部署与二进制项目的往返读写，以及异常链接、目录越界、截断数据和循环节点。测试使用系统 ImageIO 提供图片像素，Windows 版本使用 WIC，需在真机另行检查图片解码。

## 构建说明

公开仓库提供可审阅的自有实现。受许可约束的模型、音频、数据生成结果、专用图标、个人签名材料及完整资源树不包含在公开源码中。缺少这些输入时，无法由仓库单独生成完整游戏。详见[源码范围](../../README.md)、[素材与数据说明](../../NOTICE.md)和[许可](../../LICENSE)。

本次构建使用 LLVM-MinGW、Windows SDK 10.0.26100.4948 的 D3DCompiler、Microsoft.Web.WebView2 1.0.3537.50 的 x64 加载器、libsodium 1.0.20、随项目的 zlib 解压组件和 ufbx。NSIS 3.13 使用 zlib 压缩。

1. `generate.py` 提取共享的 HUD、场景、材质、工坊和编辑器代码。`web_ids.py` 从对应 SDK 头文件与加载器提取接口标识及摘要。输出写入独立构建目录。
2. `player_build.py` 调用 LLVM-MinGW，逐个检查编译结果并链接静态运行库。`--out` 指定私有构建目录，`--webview` 指向 SDK 的 `build/native`，`--sodium` 指向静态库所在的 win64 目录。发布构建可加 `--clean-objects`。资源校验所需的本地生成头文件只保存在私有构建目录中。
3. 用 `shaders.py` 在空目录中生成 HLSL。使用 `compile_shaders.cpp` 调用 SDK 编译器制作 33 份 DXBC。玩家端不需要安装编译器。
4. 主程序签名后，`package.py stage` 按文件清单组装游戏。`portable` 从同一目录生成并回读 ZIP。`installer` 为 NSIS 生成逐文件安装与卸载列表，外部签名回调负责卸载程序和安装程序。签名回调的参数依次为输入文件、签名类别和可选的目标文件。私钥由发布者单独管理。
5. 发布前请独立检查安装程序、主程序与卸载程序的 Authenticode 签名和时间戳，解开成品并与 ZIP 逐项比对。签名与时间戳不能替代 Windows 真机验收。
