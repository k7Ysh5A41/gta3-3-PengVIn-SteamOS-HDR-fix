# PengVIn SteamOS HDR Fix · R12

为原生 Linux PengVIn 的 SteamOS 游戏模式提供 X71QN 色域修正、场景亮度调节与中文面板。默认沿用 R11 的 Vanilla+、场景纸白 350 nit、峰值 420 nit、色相保持 75%，UI 亮度沿用 PV。设置里的亮度是渲染目标，面板不会改变显示器能力或系统 HDR 元数据。

[下载发行包](https://github.com/k7Ysh5A41/gta3-3-PengVIn-SteamOS-HDR-fix/releases/latest) · [发行说明](RELEASE.md)

## 从 R11 升级

完全退出 PV，在 SteamOS 桌面模式将 **PV-X71QN-R12.zip** 解压到主目录。在含有 Install.sh 的目录打开终端运行

```bash
bash Install.sh
```

返回游戏模式，使用原来的 **PV HDR Test**，保持系统 HDR 和色彩管理开启。进游戏后按主键盘 **0**，检查 HDR10、PQ + BT.2020、X71QN 矩阵与场景纸白。按 **F7** 打开设置。无需 sudo，无需另建 Steam 条目。源代码自动归档不含编译好的插件。

退出 PV 后，在同一目录执行 `bash Install.sh --restore` 可恢复 R11。安装器检查 R11 文件和本包校验值，保留原插件清单及自定义文件。回退保留已保存的 R12 配置，R11 不读取它。

## 按键

| 按键 | 功能 |
| --- | --- |
| F7 | 打开或收起 HDR 设置，关闭时退出测试图 |
| ↑ ↓ / ← → | 选择项目 / 实时调整，按住 Shift 加快调节 |
| PgUp / PgDn | 切换两页 |
| Backspace / Home | 重置当前项 / 恢复 R11 的亮度调色默认值 |
| Enter | 保存当前调节，下次启动自动读取。测试图和矩阵切换不保存 |
| 主键盘 0 | 显示或隐藏硬件监控 |
| Ctrl + 0 | 独立切换 X71QN 矩阵 |
| Shift + 0 | 暂停或恢复场景与独立 UI 调节 |
| Alt + 0 | 循环场景纸白 250、300、350、390 nit，受峰值限制 |

面板前两页的方向键等操作仅在 F7 菜单打开时生效。修改后不按 Enter，设置只在本次运行有效。保存位置是 `~/.local/share/PengVIn/native-r3/hdr-r12.profile`。主目录日志为 `~/PV-R12.log`。如需导出日志，可将环境变量 `PV_HDR_LOG_DIR` 设为当前用户可写的绝对目录。默认只写本机。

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

独立入口的设置保存在 `~/.local/share/PengVIn/hdr-r12/`。停用时恢复原启动命令并移除这次复制的插件或还原备份。此入口不改 Steam 库。尚未在目标主机验证此入口。

## 从源码构建

需要 Linux x86-64、Python 3.11+、Pillow、Noto Sans CJK Bold、GCC/G++、Rust 1.85+、Vulkan 开发头文件、glslangValidator 和 SPIRV-Tools。构建时离线生成字体标签和着色器，无需 Windows 文件或游戏资源。

```bash
bash src/build.sh
bash src/build-layer.sh
bash src/test.sh
python3 package.py --build
python3 package.py --verify
```

在安装 Mesa Lavapipe 的主机上可另设 `VK_ICD_FILENAMES` 指向其 ICD JSON，执行 `python3 tests/render.py`。测试构建仅用于软件渲染回读，不进入发行包的运行时。构建时生成的 Install.sh 校验值取决于本机工具链。

## 许可与来源

GPL-3.0-or-later，详见 [LICENSE](LICENSE)。合成器生成器改编自 PengVIn 的 pengvin-vk compose.rs 和 compose/hdr.rs，并使用 PengVIn Native Mod SDK。色调曲线参考 sov87/hdr-larp v1.3.0 的 Vanilla+ 与 scene_rdx。相关上游声明见 [R12-NOTICES.txt](src/R12-NOTICES.txt)。面板使用 Noto Sans CJK SC 字形，见 [Noto-LICENSE.txt](src/Noto-LICENSE.txt)。不包含游戏资源、PV 主程序、ReShade 或 Windows 插件。
