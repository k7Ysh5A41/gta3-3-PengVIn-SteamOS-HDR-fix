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

## LG 副屏预览

LG 保持 2560×1080，预览按 16:9 居中。副屏需要 R6.6 的独立 KDE 桌面。键鼠在主屏时，按 **Ctrl+8** 开关预览，按 **Alt+8** 切换取帧位置。预览默认关闭。用反斜杠键打开面板，PgDn 翻至第三页查看预览状态。退出 PV 后预览窗口自动关闭。

| 模式 | 取帧点与色彩处理 |
| --- | --- |
| 跟随显示（默认） | 读取已经过 X71QN 专属色域映射的 RGB10 帧，用这台屏幕的原色坐标还原亮度与颜色，再为 LG 转成 SDR。保留主屏色域压缩造成的变化。关闭矩阵时直接按 BT.2020 解释。 |
| 修正前 | 读取场景调色与界面合成后的标准 HDR10 帧，略过专用矩阵。与 PNG 共用 BT.2446 Method C 映射。 |

两者都在 Gamescope 处理和显示器内部处理之前。可以复用主屏的构图与调色，不能复制显示器发出的实际亮度。副屏预览缓冲区为 **1920×1080 SDR**。LG 保持 2560×1080，KWin 将 16:9 全屏窗口居中，两边各留 320 像素。两侧的留白在窗口之外。副屏可用区域较小时，预览按比例缩小。输入画幅不同会在 16:9 画面内部补边，保留完整画面。

若 OBS 在副屏会话能列出窗口，请用窗口采集选择 `PengVIn  ·  HDRFIX  /  LG`。采集整个屏幕时仍会得到 2560×1080。未实测 R6.6 会话的 OBS 窗口采集。

帧率上限为副屏刷新率或 60 FPS 中较低者。预览不复制声音，不写录像文件，不要求 OBS、Decky 或 VAAPI。

GPU 完成缩放和色域映射。满足导出条件时，工作线程通过 DMA-BUF 把缓冲区交给副屏 KWin。驱动或桌面不支持时，使用 Wayland 共享内存，由后台线程复制已转换的 SDR 帧。缓冲区忙时丢弃预览帧。仍有额外 GPU、显存带宽及同步开销。仅连接 R6.6 当前用户的独立副屏 Wayland 套接字，不重启桌面，不改键鼠切换、系统色彩管理或 PV 核心。

### 状态和排查

- **等待 LG 桌面**。检查 R6.6 是否已启动 KDE，且仅有一个有效的 LG 会话。副屏就绪后自动重试。不会在主屏弹出预览。
- **等待主屏 HDR**。保持 DP-1、X71QN、SteamOS HDR 和正常色彩管理，检查 PV 是否输出 HDR10。
- **连接失败、黑屏或卡住**。按 Ctrl+8 关闭预览。退出 PV，在解压目录执行 `bash Check.sh --shm`，重启 PV 重试。执行 `bash Check.sh --auto` 恢复自动选择。这两个选项只管理预览。若手动关闭了窗口，先用 Ctrl+8 关掉开关，再开一次。
- 普通桌面运行 `bash Check.sh --preview` 可检查安装文件。游戏模式的连接过程记录在 `~/PV-R13.log`，检索 LG。无需挂载 Windows 盘。
- 退出 PV 后在同一版本解压目录执行 `bash Install.sh --restore`，还原升级前的启动器和监控插件。若需卸载旧版本，按升级的反序依次回退。

此前的预览验证使用软件 Vulkan 与隔离的 Wayland 合成器。DMA-BUF 路径、实体显示器观感及对游戏帧率的影响尚未在 RX 6950 XT 双屏主机上测量。

## 截图与录像


按主键盘 8 同时保存 HDR JXR 和 SDR PNG，面板隐藏也有效。两份文件在 ~/Pictures/PengVIn，文件名含时间与实际输入尺寸。截图取自 PV 的 HDR 交换链，在 X71QN 专用显示矩阵之前，保留场景调节。游戏内已经绘制的界面可能出现在截图中。截图不需要 VAAPI，可与录制并用。一次处理一帧，连续按键可能合并。

JXR 是线性 scRGB RGBA 半浮点，80 nit 对应 1.0。PNG 使用 sRGB，按 0.26 增益映射至 225 nit 输入拐点，之后对高光作对数压缩。需要支持 HDR 的查看器显示 JXR。使用主屏实际输出尺寸截图，录制输出尺寸独立设置。反斜杠打开面板，PgDn 到第 3 页选择输出分辨率，左右调节，Enter 保存，下次开始录制时生效。

截图助手使用 Debian libjxr0t64 1.2，许可见 src/JXR-LICENSE.txt。重编译安装 libjxr-dev 和 zlib1g-dev，执行 bash src/build-shot.sh。


适用于原生 SteamOS 游戏模式下的 RX 6950 XT、X71QN 与 PengVIn。保留 R12 的场景调节与矩阵，新增进程内取帧、独立编码进程和统一的右下角面板。

## 原生安装器与回退

1. 彻底退出 PV。在 SteamOS 桌面模式把压缩包解压到主目录。
2. 在含 Install.sh 的目录打开终端，执行下面一条命令。安装后会自动检查本机 4K HEVC Main10 初始化和播放设备回环。检查只使用几帧合成画面，音频送往空输出，不保存声音。
3. 回到游戏模式，从已有的 PV 入口启动游戏。保留正常的 HDR 和系统色彩管理设置。

```bash
bash Install.sh
```

不需要 sudo、Proton、Distrobox 或 Flatpak。安装器只接受未修改的 R11、R12、R13、R13.1、R13.2、R13.3、R13.4 或本版文件。首次启用会读取原生 R12 已保存的调色配置，之后的 R13 设置另存。退出 PV 后执行 `bash Install.sh --restore` 恢复原版文件。回退保留录像与配置。安装器会在控制器和监控插件旁各保存一份 `.pre-r13.5` 回退文件，成功还原后移除。重复运行安装器不再生成新的副本。现有兼容版仅在校验通过时保留本机诊断扩展。

## 右下角统一面板

左栏始终显示 CPU、内存、显存、温度、风扇和 HDR 输出信息。右栏共三页，底栏显示录制状态、时长和文件平均码率估算。翻页不影响左栏。

| 操作 | 按键 |
| --- | --- |
| 显示或隐藏面板 | 主键盘反斜杠 `\`，与竖线共用的键 |
| 开始录制 / 停止并封装 | 主键盘 6 / 7，面板收起时也有效 |
| 切换页 | PgUp / PgDn |
| 选择 / 调节 | 上下 / 左右，按住 Shift 快调 |
| 保存下次启动配置 | Enter |
| 复位单项 / 当前分组 | Backspace / Home |
| 临时切换矩阵 / 暂停 HDR 调色 / 循环纸白 | Ctrl+0 / Shift+0 / Alt+0 |

单按 0、9、F7、F8 不占用。部分其他插件也使用反斜杠，例如 Villain Wear 的 Quick Save Look，出现冲突时可在该插件中改键。

## 录制步骤

- 保持 DP-1 正常 HDR 输出。要从 4K 画面录制，在 Steam 游戏属性中允许 3840×2160，在 PV 的显示设置选择 3840×2160。以第 3 页的「PV 实际输入」为准。安装程序不会替你改系统分辨率或 PV 配置。PV 输出尺寸不代表游戏内每个渲染阶段的尺寸。
- 打开第 3 页设定输出 1080p、1440p 或 2160p，帧率 30 或 60，目标码率 50–300 Mbps，默认 4K60、150 Mbps。16:9 源分辨率和录像不一致时会在 GPU 端缩放。若输入为 1440p，4K 文件只包含放大后的 1440p 细节。输入帧率不足时，固定帧率编码会重复画面。
- 「修正前」是推荐的通用 HDR 录像设置。它保留场景调色及 UI，跳过 X71QN 专用的最后一步色域矩阵。「跟随显示」包含当前启用的矩阵。两者均在 Gamescope 和显示器处理之前取帧，PV 已绘制的面板也会录进去。收起面板再按 6 可得到干净画面。
- 声音默认录制当前系统播放设备的回环，包括游戏和其他应用的声音。不会打开麦克风。编码为双声道 AAC 48 kHz、320 kbps。也可以在第 3 页关闭声音。第 3 页的参数在下一次开始录制时生效。
- 按 6 开始，重复按 6 不会重开文件。按 7 结束，等状态变为「已保存录像」再退出。录像中途切分辨率、HDR 断开、剩余空间低于 2 GiB 或编码长时间不响应会提前停止。建议先录十秒试播。150 Mbps 每分钟约 1.13 GB。
- 视频格式为 MKV、HEVC Main10、BT.2020 非恒定亮度、PQ、10 位有限范围。不会把 420 nit 调色目标伪装成实测 MaxCLL / MaxFALL。若有 ffprobe，封装后还会验证帧尺寸、颜色标签、位深与所选音轨。异常文件保留为 .partial.mkv。

## 保存位置与检查

默认目录为 `~/Videos/PengVIn/`。想存到其他盘，请先在 Dolphin 挂载该盘并创建目录。运行 `bash Check.sh --output "/已存在的绝对目录"` 保存路径。执行 `bash Check.sh --output default` 恢复默认。路径配置位于 `~/.config/PengVIn/recording-r13.txt`。使用跨系统分区前确认它可写、容量充足，录制时不要卸载。

离线包自带 FFmpeg 7.1.6 和 ffprobe。安装时先检查现有工具。如果没有或缺少必要功能，就把专用版安装到 `~/.local/share/PengVIn/native-r3/x71qn-r13.5/`。它们只供此启动器调用，系统软件和其他程序的 PATH 不变。专用版支持 HEVC VAAPI、P010、HDR 标记、Matroska、AAC 和 PulseAudio 系统声音输入。需保留系统提供的 libva.so.2、libva-drm.so.2、libpulse.so.0 和 AMD Mesa 硬编驱动。

若已有的 FFmpeg 通过功能检查却在运行时失败，可退出 PV 后执行 `bash Install.sh --bundled` 强制启用随包版本。运行 `bash Check.sh` 可单独复检。若只提示声音回环不可用，可先在第三页关闭声音试录。若提示缺少渲染节点或硬编初始化失败，需检查本机显卡、驱动和访问权限。检查使用六帧 4K 合成画面，不能测出游戏实际能否维持每秒 60 帧。

故障日志为 `~/PV-R13.log` 和 `~/PV-Recording.log`，在下次启动前复制。若出现「未匹配 HDR」，检查 DP-1、游戏模式、HDR 和 PV 实际输入。若发生「编码或音频失败」，可在第 3 页关闭声音，重新按 6 排查。若丢帧持续增加，尝试 4K30 或 1440p60。录制使用三帧异步读回，需额外显存和内存带宽。丢帧计数包含读回队列拥塞及 FFmpeg 报告的丢帧，不含游戏本身未生成的帧。

## 调节范围

| 分组 | 可调项目 |
| --- | --- |
| 第 1 页 | 色调映射、峰值亮度、场景纸白、UI 亮度、曝光、高光、阴影、对比度、饱和度、高光饱和度 |
| 第 2 页 | 色相保持、黑位修正、高光去色、肩部起点、白色裁切、附加暗角、附加渐变、场景混合、测试图、HDR 调节 |

- 峰值 200–4000 nit，场景纸白 80–500 nit，UI 亮度跟随 PV 或 50–500 nit，步长 5 nit。降低峰值时，纸白最多为峰值减 5 nit。X71QN 本包建议保留 420 nit。
- 提供 Vanilla+、RenoDRT、ACES、DICE、Reinhard、Neutwo、ExpRolloff 七种曲线的显示端适配。肩部起点不作用于 Neutwo，白色裁切不作用于 DICE 和 ExpRolloff。测试图显示峰值或纸白方块与十阶灰阶。
- 色彩调节运行在 PV 的显示合成阶段，附加暗角、渐变和场景混合只处理已输出的图像。没有游戏内部 LUT、原生暗角移除或 PsychoV35 高级选项。效果与 Windows LARP HDR 的场景内部处理可能不同。
- 独立 UI 仅处理识别出的非色键 SDR 叠加层，已合入 3D 画面的文字、PQ 叠加层无法分离。调节后可查看面板下方的匹配状态。未命中时保留原层，避免全屏一起增亮。

## 适用范围

按 RX 6950 XT（1002:73a5）、DP-1、X71QN 原色坐标和 Gamescope HDR10 PQ / BT.2020 配置匹配。先识别启动时的显示元数据和 Vulkan 交换链，再匹配 PV 合成器的着色器指纹。仅本次启动启用本地图层，不写系统色彩设置。其他显示器、不同输出口或新版 PV 可能不会匹配。未识别场景时，色域矩阵仍可能独立启用。

### 没有 R11 的原生 PV 用户

也可使用独立启动入口，前提是已经有能直接运行的原生 PV、兼容的 ABI 1.4 和上述硬件配置。保留完整解压目录，确认没有同名插件后，将 HardwareMonitor 文件夹复制进 PV 的 mods 目录。原来已有同名插件的用户请先单独备份，避免重复载入。在原启动环境中用下列方式启动，将路径和参数换成原本可用的设置。

```bash
bash Launch.sh /绝对路径/原生PV程序 [原启动参数...]
```

独立入口的设置保存在 `~/.local/share/PengVIn/hdr-r13/`。停用时恢复原启动命令并移除这次复制的插件或还原备份。此入口不改 Steam 库。尚未在目标主机验证此入口。

## 从源码构建

从 GitHub 仓库检出后先执行 `python3 prepare.py`，会校验并从仓库自带的分卷和增量组件还原运行库、FFmpeg 源码和完整 ZIP。发行版压缩包内已经含有完整源码、运行库和编译脚本。预览需要 libwayland-client、wayland-scanner 和 wayland-protocols 开发包。独立的 Wayland 测试还需 libwayland-server。预览可在构建图层后运行以下测试。

```bash
bash tests/wayland.sh
g++ -std=c++17 -O2 -Iheaders/include tests/preview.cpp -l:libvulkan.so.1 -pthread -o /tmp/pv-preview-test
/tmp/pv-preview-test
```


构建图层和面板需要 Linux x86-64、Python 3.11+、Pillow、Noto Sans CJK Bold 和 GCC/G++。发行包包含本次构建所用的着色器头文件及精简版 Vulkan-Headers。运行 `bash tests/scene.sh` 可在无 GPU 环境测试场景判断、调色控制、UI 分离和回退。安装 libshaderc.so.1 时会额外验证三种编译优化级别。

需要重新生成着色器时，现代合成器执行 `python3 -B build_shaders.py`（使用 libshaderc.so.1），旧合成器与矩阵、截图和预览内核执行 `bash src/regenerate-legacy.sh`（需要 Rust 1.85+、glslangValidator 和 SPIRV-Tools）。完成后再次编译图层。

```bash
bash src/build.sh
bash src/build-layer.sh
bash src/build-preview.sh
bash src/test.sh
bash tests/scene.sh
python3 tests/desktop.py
bash tests/wayland.sh
python3 tests/recording.py
python3 package.py --build
python3 package.py --verify
```

在安装 Mesa Lavapipe 的主机上可另设 `VK_ICD_FILENAMES` 指向其 ICD JSON，执行 `python3 tests/render.py`。测试构建仅用于软件渲染回读，不进入发行包的运行时。构建时生成的 Install.sh 校验值取决于本机工具链。

## 许可与来源

GPL-3.0-or-later，详见 [LICENSE](LICENSE)。合成器生成器改编自 PengVIn 的 pengvin-vk compose.rs 和 compose/hdr.rs，并使用 PengVIn Native Mod SDK。色调曲线参考 sov87/hdr-larp v1.3.0 的 Vanilla+ 与 scene_rdx。相关上游声明见 [R12-NOTICES.txt](src/R12-NOTICES.txt)。面板使用 Noto Sans CJK SC 字形，见 [Noto-LICENSE.txt](src/Noto-LICENSE.txt)。不包含游戏资源、PV 主程序、ReShade 或 Windows 插件。

## 源码和许可

新版合成器适配使用 [PengVIn 7202b57c 的 GLSL](https://github.com/LloydNicholson/PengVIn/tree/7202b57c98f88aa8a8092e058fbd2d0b77c1346e/crates/pengvin-vk/src/vk/compose) 和本项目的调色代码。见 `src/quad.vert`、`src/pixel.frag`、`src/plane.frag`、`src/pq.glsl`、`src/colour.glsl`、`build_shaders.py`、`LICENSE` 和 `src/R12-NOTICES.txt`。随包头文件来自 [Vulkan-Headers v1.3.296](https://github.com/KhronosGroup/Vulkan-Headers/tree/v1.3.296/include)，许可随附在 `headers/`。

## 随附的独立工具

FFmpeg 与 ffprobe 采用 LGPL-2.1-or-later。media 目录含完整未修改的 FFmpeg 源码、授权文件、来源及构建脚本。使用 `bash media/build.sh` 可重新编译，生成的文件在 media/build。将重编译的 ffmpeg 和 ffprobe 复制到 media 后再运行打包命令。可独立替换私有目录中的这两个程序。换回随附版本后可使用原安装器进行校验和回退。
