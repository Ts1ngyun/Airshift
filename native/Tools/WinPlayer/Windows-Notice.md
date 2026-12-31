## 本次 Windows x64 交付

Airshift 0.2.16 为供个人验收的 Windows 候选构建，仍待真机试飞。使用项目共用 C++20 模拟核心和 Windows 独立桌面程序，使用 Direct3D 11、Direct2D、DirectWrite、Windows Imaging Component、WinHTTP、系统音频组件及本机的 WebView2。此运行包未包含 Unreal Engine 或编辑器。飞行与导弹使用同版运行表，模拟函数和曲线实现由 Airshift 编写。可核实的原表字段及第三方资源仍按下方来源说明处理。

- Microsoft WebView2 SDK 1.0.3537.50 的 x64 加载器随包分发。[许可](../../LICENSES/WebView2-LICENSE.txt)及[声明](../../LICENSES/WebView2-NOTICE.txt)适用。WebView2 Runtime 由微软提供，适用其独立条款。
- [libsodium 1.0.20](../../LICENSES/libsodium-LICENSE.txt) 用于签名验证。Windows 系统 CNG 用于摘要和受保护资源读取。ZIP 解压使用 [zlib](../../LICENSES/zlib-LICENSE.txt) 的只读组件。
- 编译工具使用 [LLVM-MinGW](../../LICENSES/LLVM-WinPlayer-LICENSE.txt)。安装器用 [NSIS 3.13](../../LICENSES/NSIS-COPYING.txt) 制作，使用 zlib 压缩。本包未附带开发工具、Windows SDK 或编译器。
- 主程序、安装程序、卸载程序由 Ts1ngyun 自签名。签名用于检查文件来源与完整性，无法保证 Windows 信任该发布者。请从作者处独立核对 SHA-256，请勿关闭安全功能或把自签名证书导入受信任根存储。
- 工坊内容和第三方素材另受各自许可约束。请参阅[工坊说明](Workshop-Windows.md)和[游玩须知与免责声明](../../DISCLAIMER.md)。
