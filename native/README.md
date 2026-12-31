# 掠空 · 0.2.16 原生试飞版

只想练几把，可以直接[下载本体](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)。Apple 芯片、macOS 14 或更新系统。游戏用 C++20 模拟、Metal 绘制。这个版本使用本地临时签名，未经 Apple 公证。请核对发布页的 SHA-256。

**Windows x64 版等待真机验收。** 安装版和免安装 ZIP 已完成构建、文件比对和签名核验，目前仅提供[桌面端源码](Tools/WinPlayer/README.md)与[验收步骤](Tools/WinPlayer/TEST-WINDOWS.md)。正式下载请以发布页为准。

两端用相同的 C++20 代码模拟飞行、武器和训练。Mac 用 Metal 和 WebKit，Windows 用 Direct3D 11 和 WebView2。仓库保留虚幻引擎工程与适配接口，独立桌面版不依赖 UE 运行环境。根目录的 [Airshift.html](../Airshift.html) 属于 v2.1.3 网页版。

![机库实机画面](screens/hangar.png)

## 切换中文

机库右上角点 **训练设置**，顶部可以随时切换原版 **简体中文** 和 **极其猫中文**。进入「音画」，同一句 AA 级景区提示会随选择变化。点 **应用并返回** 保存，下次启动继续用这一套。按 Esc 可以放弃修改。飞行中也能按 Esc，在「音画」末项切换。

默认使用简体中文。第二套文字收录了回传稿的 943 个不同改写原句，另补了 34 条新机库用语。没有对应改稿的内容沿用原文。机库、教学、局内提示和编辑器共用同一份文字表。武器告警、按键、数值、语音与个人命名不跟着改。

![两套中文的设置和示例](screens/language.png)

## 工坊

在机库按 **G** 打开「创意工坊」，可浏览地图、涂装，管理安装和导出个人作品。两张地图沿用 0.2.15 的签名包。只有装好的地图才出现在相应训练中。Mac 版首次启动会尝试从旧版复制设置、已验证的地图、涂装和个人草稿，原存档留在原处。

游戏训练可以离线进行。刷新工坊和下载才需要联网，浏览和下载都不用 GitHub 帐号。投稿可选网页操作或本机已登录的 GitHub CLI，发布前另行确认。导出和测试不会替玩家投稿。如果 Mac 无法显示透明的本地 WebKit 机库，游戏会回退到原生机库。

## 先试一局

想练扭毒刺，选小鸟，在自定义训练里只勾毒刺。开局先飞一遍，回到机库按 O 看上局，换个角度看自己在哪一下丢了速度。想练咬尾就选固定翼，进狗斗，关掉对手开火。跟得上了再打开。

| 这次可以试什么 | 观察什么 |
|---|---|
| AA 手动，甩一下鼠标后松手，再反向 | 第一、第三人称的主准星都在中心。炮塔受当帧转速限制，松手后不会补转。预判点能随飞机移动。车外按 430 米校准，近处有视差。 |
| 固定翼对固定翼，开新局 | 对手会争取切入机炮能打到的角度，主动变向、变速与脱离。本版沿用第 14 版回放。看旧录像时保留旧的动作规则。 |
| 只装一张地图 | 机库按 G 选择下载，也可按 I 或拖入地图 ZIP。预设仅在安装后出现在适用模式里。未安装时可直接玩霜湾。 |
| 给朋友出一道练习题 | 在编辑器里布置目标后导出。攀升和航天基地仅分享个人部署 JSON。自建地图及涂装请确认分享权限。 |

[操作与键位](Play-0216.txt) · [地图和投稿](../workshop/README.md) · [工坊操作](Tools/Workshop/README.md) · [须知](DISCLAIMER.md) · [素材和数值依据](NOTICE.md)

## 这份源码能做什么

本目录公开自有模拟逻辑、Mac 和 Windows 运行入口、编辑器、工坊工具及相关测试。根目录仍是已有的网页和 Electron 版本。版本号与打包方法相互独立。

| 位置 | 内容 |
|---|---|
| [Source/Airshift/Sim](Source/Airshift/Sim) | 机动、输入、机载弹药、对手决策、训练、回放 |
| [Source/Airshift](Source/Airshift) | 通用场景、界面和引擎接入代码 |
| [Tools/MacPreview](Tools/MacPreview) | Mac 运行入口，Metal 渲染、键鼠、地图与涂装编辑器 |
| [Tools/WinPlayer](Tools/WinPlayer) | Windows 运行入口、Direct3D 11 场景、输入、工坊编辑器与打包工具 |
| [机库和界面文字](Tools/MacPreview/Deck) | 只加载本地文件的机库、设置、工坊页面与可选中文词表 |
| [界面测试](Tools/MacPreview/Tests) | 文字表校验与仅在独立测试构建中可用的界面回归 |
| [Tools/Workshop](Tools/Workshop) | 本地资料库、HTTPS 传输、签名校验、发布和投稿工具 |
| [Tools/Calibration](Tools/Calibration) | 对既有导出记录的字段核查和测试工具 |
| [Tests](Tests) | 核心模拟的回归测试源代码 |
| [Tools/Editorial](Tools/Editorial) | 提取界面文字与核对回传稿。不会修改玩家文件或自动替换文案 |

**这个公开目录不能独立重建完整试玩包。** 未公开原游戏导出资料、地图和载具的原始网格与贴图、音频、开发记录、旧版回归样本及签名私钥。Content 中的构建输入、Build/Mac/Resources/DeckViews 下的两张地图实机图、Windows 发行图标、Examples、Reports、外部核验目录和数据生成的 DeliveryMesh.inl、AADriveFields.h、RangeFields.inl、TrackingFields.inl、TrainingFields.inl、LaunchFields.inl 等依赖也没有随源码提供。完整项目的回归程序和打包脚本需要对应的授权输入。公开用户可独立检查签名目录，运行文案提取，或直接使用已发布的程序和工坊包。

仅检查目录，可在仓库根目录运行下列命令。需要 Python 3.11 以上版本，依赖安装后即可离线验签。

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r native/Tools/Workshop/requirements.txt
.venv/bin/python -B native/Tools/Workshop/catalog_tool.py workshop/catalog.json
```

运行文案导出和校对只依赖 Python 标准库。公开目录的结果只覆盖公开源文件中的静态文字。

```sh
python3 -B native/Tools/Editorial/export_copy.py .work/copy
python3 -B native/Tools/Editorial/check_copy.py .work/copy/03-现版文案.json .work/copy/04-回传模板.json
```

在仓库根目录可用 C++20 编译器独立检验两套中文，无需美术资源。

```sh
clang++ -std=c++20 native/Tools/MacPreview/Tests/CheckLanguage.cpp -o /tmp/airshift-check-language
/tmp/airshift-check-language native/Tools/MacPreview/Deck/zh-cat.json
```

## 测试范围

0.2.16 完整开发副本通过 69 项核心程序及 813 帧 Metal 交互测试。独立测试版用全新存档检查了两套中文的预览、放弃、保存及重启，九项训练、回放、八页设置、地图和涂装的导出与恢复。测试用投稿服务只做模拟，正式包不含该入口。两张地图从在线目录实际下载、验证和启用。

0.2.15 的狗斗基准沿用至今。用同一组 400 场固定翼脚本对练比较，出现连续 30 秒未开火的场次从 165 场降到 5 场，整场未造成伤害的场次从 23 场降到 0 场。另 192 场含变向与回火的脚本中，最长停火约 41.5 秒。对手需要射击角度、视线和弹药，不能保证任何对局持续开火。这些结果仅反映测试脚本，不代表真人体验或原游戏实现。

四份运行表与上一版一致。只在读取时解封，逐步比较 4,200 个模拟步的状态和事件均一致。封装不能防止本机用户取得已读取的内容。游戏内课程没有经过完整人工核验。

## 使用范围

- [MIT](LICENSE) 适用于作者有权许可的自有代码。第三方库保留各自许可。
- 有权许可的原创调校汇编与练习部署按 [Airshift-NC-1.0](LICENSES/Airshift-NC.md) 提供，未经另行许可不得商用。此处的非商业限制不改变既有代码的 MIT 许可。
- 游戏素材和原始参数的权利归相应权利人。模型、贴图、音效、截图中的其他作品和原始数据均不因公开而获得再许可。游戏运行逻辑含项目方重新实现和估算的部分，不能据此推断原游戏内部算法。
- 提交者对其工坊作品负责。作者及维护者在法律允许范围内免责，依法不能免除的责任不受影响。侵权问题请通过[反馈渠道](https://github.com/Ts1ngyun/Airshift/issues/new?template=rights.md)提供作品链接和权属线索，核实后会采取相应措施。
