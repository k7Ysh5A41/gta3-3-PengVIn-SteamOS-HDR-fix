# PengVIn SteamOS HDR Fix · R13.2 截图与录制试用版

在仓库根目录执行 `python3 prepare.py`。它会合并 dist 下的分卷，校验 SHA-256，恢复 FFmpeg 对应源码，并逐项检查安装包与仓库的源文件。

将生成的 `dist/PV-X71QN-R13.2.zip` 解压到主目录。在解压后的 PV-X71QN-R13.2 目录执行 `bash Install.sh`。具体操作和硬件要求见 [README.md](../README.md)。

按 `\` 开关右下角面板，主键盘 `6` 开始、`7` 停止，`8` 同时保存 HDR JXR 和 SDR PNG 到 `~/Pictures/PengVIn/`。默认 4K60 HEVC Main10，目标 150 Mbps。RX 6950 XT 的实机性能与长时间音画同步仍待验证。
