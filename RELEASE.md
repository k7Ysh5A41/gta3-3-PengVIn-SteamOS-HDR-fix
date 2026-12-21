## R13.3 · LG 副屏实时预览

下载 `PV-X71QN-R13.3.zip`。这是给 RX 6950 XT、X71QN 和 SteamOS-DualScreen R6.6 的离线包。GitHub 自动生成的 Source code 缺少已编译组件。

1. 在 SteamOS 普通桌面彻底退出 PV，把 ZIP 完整解压到 Linux 主目录。在解压目录执行 `bash Install.sh`。沿用已有的 R11 至 R13.2 安装及已保存的 R13 参数。
2. 返回游戏模式，等 LG 出现 KDE 桌面，启动已有的 PV HDR Test。键鼠在主屏时按 **Ctrl+8** 开关副屏全屏预览，使用主键盘数字行。
3. 默认跟随显示。按 **Alt+8** 在 X71QN 矩阵前后切换。反斜杠打开面板，PgDn 翻到第三页查看连接状态。按 Ctrl+8 关闭后副屏恢复原桌面。
4. 卸回上一个版本时先退出 PV，再执行 `bash Install.sh --restore`。

保留主屏 HDR。LG 采用 SDR 映射，16:9 画面居中显示，最高 60 帧。预览不经过 OBS 或视频编码。输出包含 PV 已绘制的 HUD 和面板，取帧早于 Gamescope、Steam 叠加层及显示器内部处理。

本版为硬件定向版本。通过 Vulkan 软件渲染、隔离 Wayland 共享内存传帧、面板和录制回归测试。RX 6950 XT 到 LG 的 DMA-BUF 直传与实际双屏表现尚待实机验证。可用 `bash Check.sh --shm` 先切换到共享内存模式，再启动 PV。
