## R13.5 · 新版 PengVIn HDR 场景调色修复

下载附件 **PV-X71QN-R13.5.zip**。已安装原生 R11 至 R13.4 的用户可在普通 SteamOS 桌面退出 PV，解压后运行 `bash Install.sh`。无需重装 PV、更新显卡组件或修改双屏配置。使用原来的游戏入口启动。

- 修复官方 unstable 构建 `7202b57c98f8-0576a887` 已输出 HDR10、场景调色仍停在「等待匹配」的问题。保留旧版合成器支持。
- 新增只读静态检查和 Vulkan 运行时匹配。在目标管线或参数不符合预期时保留原始绘制。进入 3D 场景后可检查面板「场景已启用」或日志中的 `scene status=1`。
- 合入 R13.4 的 LG 副屏 16:9 居中预览。Ctrl+8 开关预览，Alt+8 切换取帧位置。仅副屏预览需要 SteamOS-DualScreen R6.6。
- 保留现有调色和录制设置。退出 PV 后在同一目录运行 `bash Install.sh --restore` 回退。原生安装后可运行 `bash Check.sh --scene` 进行静态检查。

RX 6950 XT、DP-1 上的 X71QN 与上述 PV 构建已实机确认 HDR 场景匹配。其他输出和版本需要单独验证。UI 亮度仍取决于是否存在独立的 UI 图层。

Linux x86-64。首次使用和源码构建请参阅 README。校验文件 **SHA256SUMS** 中的路径相对于仓库根目录。
