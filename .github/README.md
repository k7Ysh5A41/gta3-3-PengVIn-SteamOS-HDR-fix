# PengVIn SteamOS HDR Fix · R13.5 更新

## PV-OBS 1.1 · SteamOS 游戏模式直采

[下载安装包](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/raw/refs/heads/main/dist/PV-OBS-1.1.zip) · [安装、还原与诊断](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/tree/main/capture/pv-obs)

已有适配的 native-r3 环境请退出 PV 和 OBS，解压 PV-OBS-1.1.zip 后在包内运行 `bash Install.sh`。从普通 OBS 添加「PV 游戏画面 (SDR)」，默认跟随 OBS，声音单独采集。安装过 1.0 可直接升级。切勿再用下方旧增量包覆盖直采图层。首次安装先准备好兼容的 HDR 环境，独立启动模式不适用。

在 RX 6950 XT 双屏环境中，使用者已反馈 1.1 采集正常。暂无新版逐帧测量。SDR 截图、录像和 XeSS FG 每一帧的覆盖率仍需分别实测。升级会移除三个旧采集入口，保留普通 OBS 和浏览器资料。还原用包内 `bash Install.sh --restore`。

## 基础 HDR 安装与历史更新

**[下载 PV-HDR-SDR-0f70610.zip](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/raw/refs/heads/main/dist/PV-HDR-SDR-0f70610.zip)** · [官方 PengVIn unstable](https://radicle.network/nodes/oak.radicle.garden/rad:z2K8fticzSEZb5PF9YDFk2GHY3V3b/remotes/z6MkkqggdCL9gzKmDcrEYVjT4NW5TbB8E6jmkrnW34sj9oih/history/unstable)

官方 unstable `0f70610` 已通过实机反馈验证。交换链重建后，图层会在下一次匹配到场景时重新上报状态。PNG 截图和 Ctrl+8 副屏预览统一采用 BT.2446 Method C，保留主屏 HDR、HDR JXR 和 HDR 录像。参考 [sorayuki/obs-bt2446](https://github.com/sorayuki/obs-bt2446)，无需 OBS。

## 已有 R13.5 图层

1. 在 SteamOS 桌面退出游戏和启动器，解压上方增量包，在解压目录运行 `bash Update.sh`。已装过单独的 0f70610 修复也可直接更新。兼容使用同一图层的 R13.4 目录。
2. 进入 3D 场景后用反斜杠键检查场景纸白。按 8 截图，Ctrl+8 打开预览。用 Alt+8 切换到校色前取帧可对比 PNG。跟随显示模式保留主屏色域压缩造成的差异。
3. 如需回退，退出 PV 后执行 `bash Update.sh --restore`。保留 `~/pv_logs/PV-SDR-rollback.zip` 直到确认无需回退。

增量包 SHA-256 为 `4138870768bf0daa09ed607561ad9fe155d6e42757d155c2089ea28e210bef65`。此前 v1.1.5 发布附件不含本次修复。

## 从源码包准备完整安装包

在全新源码目录运行 `python3 prepare.py`，解压生成的 `dist/PV-X71QN-R13.5.zip`。从更早的原生版本升级可用 `bash Install.sh`，首次使用请看独立启动说明。需要重新编译图层和截图程序时，可在准备好 Vulkan 头文件、glslang、SPIRV-Tools 和 JXR 开发库后运行 `bash src/build-sdr.sh`。

本项目针对 Linux x86-64、SteamOS 游戏模式、RX 6950 XT 和连接 DP-1 的 X71QN。静态检查未识别新版本时仍会进行 Vulkan 运行时匹配。进入场景后可在 `~/pv_logs/PV-R13.log` 或 `~/PV-R13.log` 检查 `scene status=1`。

[完整使用说明](../README.md)
