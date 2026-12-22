# PengVIn SteamOS HDR Fix · R13.5

**[下载 v1.1.5 离线安装包](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/releases/download/v1.1.5/PV-X71QN-R13.5.zip)** · [发行说明和校验文件](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/releases/tag/v1.1.5)

修复新版 PengVIn 能输出 HDR10，但调色面板一直显示「等待匹配」、场景纸白显示「未检测到」的问题。适配已验证的官方 unstable 构建 `7202b57c98f8-0576a887`，同时保留旧合成器支持。目标环境为 Linux x86-64、SteamOS 游戏模式、RX 6950 XT 和连接 DP-1 的 X71QN。LG 副屏和 SteamOS-DualScreen R6.6 只用于可选预览。

## 安装和验证

1. 在普通 SteamOS 桌面退出游戏和 PV 启动器。下载 `PV-X71QN-R13.5.zip` 并完整解压到主目录。GitHub 自动生成的 Source code 压缩包需要先运行 `python3 prepare.py` 才能还原二进制组件。
2. 已安装原生 R11 至 R13.4 的用户在解压目录执行 `bash Install.sh`。保留原有调色、录制和启动配置，无需 sudo。首次使用请先看下方独立入口说明。
3. 回到游戏模式，用原有入口启动 PV。进入实际 3D 场景后，按主键盘反斜杠打开面板，确认显示「场景已启用」且场景纸白可调。仅显示「X71QN 矩阵已启用」只能确认输出矩阵状态。

安装后可在普通桌面执行 `bash Check.sh --scene`，只读检查当前官方 PV 的着色器。静态检查未命中时，运行时还会核对 Vulkan 模块、采样器布局、管线和绘制参数。独立入口直接使用运行时匹配。若没有匹配，插件保留对应的原始绘制。

实机已验证上述构建的 HDR 场景匹配和纸白调节路径。可在 `~/PV-R13.log` 中检索 `scene status=1` 确认场景管线生效。UI 亮度取决于 PV 是否提供可分离的 UI 层。其他显示器、接口或后续 PV 构建仍需分别验证。

[完整使用说明、独立启动、预览与源码构建](../README.md)
