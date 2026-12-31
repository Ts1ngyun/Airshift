# 地图工坊独立验证

在 AirshiftUE 项目根目录运行。需要 macOS 14 或以上、Command Line Tools、Python 3 和 Blender。Blender 仅用于临时生成一个静态 FBX 测试文件，运行游戏无需安装。

```sh
python3 -B Tools/MacPreview/MapLab/Checks/check.py
python3 -B Tools/MacPreview/MapLab/Checks/check.py --sanitize
```

可用 `--output 新目录路径` 保留界面截图、测试结果、原创霁岚机场及两份部署配置。目录必须是新的。若 Blender 安装在别处，使用 `--blender 可执行文件路径`。所有测试读写临时用户目录，AppKit 事件直接传给隐藏测试窗口。启动 Blender 时加载出厂设置并禁用脚本自动执行。

脚本单独编译 `Terrain.cpp`、`MapLayout.cpp` 和 `ModelFormats.cpp`。`Inspect.mm` 包含工坊实现以检查内部状态，测试程序不需重复编译 `MapLab.mm`。游戏本体仍由 `Tools/MacPreview/player.py` 编译并链接工坊。

测试覆盖四种模型格式、层级变换、单位和镜像、贴图、异常引用与损坏文件、方案往返保存、运行时高度、二维节点操作、三维视图、窗口按钮、取消与恢复。加上 `--sanitize` 后，所有编译单元同时启用 AddressSanitizer 和 UndefinedBehaviorSanitizer。
