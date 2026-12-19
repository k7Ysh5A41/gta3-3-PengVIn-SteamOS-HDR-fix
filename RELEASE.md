# R13.2 离线版

按主键盘 8 同时保存 HDR JXR 和 SDR PNG，面板隐藏也有效。两份文件在 ~/Pictures/PengVIn，文件名含时间与实际输入尺寸。截图取自 PV 的 HDR 交换链，在 X71QN 专用显示矩阵之前，保留场景调节。游戏内已经绘制的界面可能出现在截图中。截图不需要 VAAPI，可与录制并用。一次处理一帧，连续按键可能合并。

JXR 是线性 scRGB RGBA 半浮点，80 nit 对应 1.0。PNG 使用 sRGB，按 203 nit 参考白转换，高光平滑压缩并限制超色域色度。需要支持 HDR 的查看器显示 JXR。使用主屏实际输出尺寸截图，录制输出尺寸独立设置。反斜杠打开面板，PgDn 到第 3 页选择输出分辨率，左右调节，Enter 保存，下次开始录制时生效。

支持从 R11、R12、R13、R13.1 升级。请彻底退出 PV，在解压目录执行 bash Install.sh。回退用 bash Install.sh --restore。截图助手使用 Debian libjxr0t64 1.2，许可见 src/JXR-LICENSE.txt。重编译安装 libjxr-dev 和 zlib1g-dev，执行 bash src/build-shot.sh。


主键盘反斜杠键 `\` 开关右下角面板，主键盘 6 开始录制，7 停止。主键盘 0、9、F7 和 F8 不再单独绑定。保留 Ctrl+0、Shift+0 和 Alt+0。

左侧显示硬件数据，右侧用 PgUp / PgDn 切换 HDR 与录制参数。录制默认设置为 3840×2160、60 FPS、150 Mbps、HEVC Main10、BT.2020 PQ、双声道 AAC、MKV。请检查第 3 页的 PV 实际输入分辨率。录制分辨率与游戏渲染分辨率分别设置。

支持从 R11、R12、R13 或 R13.1 直接升级。关掉游戏并解压，进入安装包目录运行 `bash Install.sh`。自动检查并按需补装私有 FFmpeg 及 ffprobe，同时预检本机硬编与音频。无须更改 Steam 快捷方式。

已进行软件 Vulkan 取帧、10 位像素校验、模拟音视频封装以及升级回退测试。尚未验证 RX 6950 XT 在实际游戏负载下的编码吞吐和长时间音画同步。
