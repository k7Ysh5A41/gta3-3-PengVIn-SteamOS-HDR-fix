## X71QN 中文 HDR 设置面板

下载 **PV-X71QN-R12.zip**。已安装 R11 的用户请退出 PV，在 SteamOS 桌面解压后执行 `bash Install.sh`，继续使用原来的 PV HDR Test。回退使用 `bash Install.sh --restore`。

- F7 打开两页共 20 项调节，方向键修改，PgUp / PgDn 翻页，Enter 保存，Home 恢复 R11 调色默认值。
- 默认保留 X71QN 矩阵、350 nit 场景纸白、420 nit 峰值与 PV 原 UI 亮度。保留 0、Ctrl+0、Shift+0、Alt+0。
- 支持七种显示端曲线和独立 SDR UI 调节。未移植 PsychoV35、内部 LUT 和游戏原生暗角移除。默认日志位于主目录，跨分区导出改为可选。
- 目标为 SteamOS 游戏模式、原生 PengVIn、RX 6950 XT、X71QN 接 DP-1。其他配置可能无法启用。
- 已验证 SPIR-V、软件 Vulkan 渲染回读、中文面板操作和 R11 升级回退。R12 尚待目标硬件实测。

安装、构建和限制详见仓库 README。
