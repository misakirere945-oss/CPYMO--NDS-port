# 魔法使之夜 · NDS 专用移植版

**WITCH ON THE HOLY NIGHT / Mahoyo · v0.3.35**

游戏移植与专用适配：Shanaᴱᵛᵉʳ¹⁷（游戏内署名 Shana）；测试与问题反馈：黑漆漆的炸弹魔。

直接上游为 [NDS CPyMO](https://github.com/Blueteemo/CPyMO)，NDS 平台维护者为千岚之夏（Blueteemo）。继续保留 CPyMO、PyMO 与第三方组件作者和许可证。

## 下载

[进入魔夜 v0.3.35 发布页](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/mahoyo-v0.3.35)

发布页仅保留 **8 卷完整总包和专用源码包**。游戏玩家下载 `complete.zip.001` 至 `.008` 全部8卷，放在同一文件夹，用7-Zip或WinRAR只解压 `.001`，软件会自动读取后续卷。

总包已包含配套本体、最终修复内容和 TWiLight Menu++ 预览图，无须单独下载补丁。源码包仅供开发者使用。详细步骤见[安装说明](INSTALL.md)，校验值见[SHA-256 校验表](SHA256SUMS-MAHOYO-v0.3.35.txt)。

## 双屏与功能

- 固定双屏阅读：上屏场景、CG 与演出，下屏正文。
- 原作风格标题、章节结束菜单、书架、游戏内菜单、设置和存读档。
- 书架按进度解锁，点书直接阅读；鉴赏按阅读解锁。
- CG / 背景与音乐鉴赏、可保存设置、缩略图存档及对话历史。
- 蓝色触摸波纹与菜单操作音；OP / ED 固定署名段在下屏同步显示。
- 场景内容保持 256×144，嵌入 256×192 原生画布；复杂演出采用离线合成，帧率按片段配置。

本作使用专用本体，不与仓库根目录的通用 NDS CPyMO 源码混用。

## 源码与构建

| 路径 | 内容 |
| --- | --- |
| [source/mahoyo-nds-v0.3.35-source.zip](source/mahoyo-nds-v0.3.35-source.zip) | 完整专用引擎、构建输入、第三方许可和转换 / 修复配方存档 |
| [runtime/nds/](runtime/nds/) | 可在线阅读的 NDS 主程序、双屏、菜单、音频、鉴赏和资源读取源码快照 |
| [runtime/core/](runtime/core/) | 可在线阅读的对应 CPyMO 核心源码快照 |
| [tools/](tools/) | 核心转换、图层合成、流编码与最终修复脚本快照 |
| [BUILD.md](BUILD.md) | 重建本体与转换工具的使用边界 |
| [BUILD-VERIFICATION.json](BUILD-VERIFICATION.json) | 本轮干净目录重建记录 |
| [SOURCE-ORIGIN.json](SOURCE-ORIGIN.json) | 来源、版本和本体 SHA-256 |
| [CHANGELOG.md](CHANGELOG.md) | 维护版变化与兼容说明 |

`runtime/` 和 `tools/` 是便于在线审阅的精选源码镜像。**重建时下载完整源码 ZIP**，其中保留编译所需的原始目录结构、字体源、解码器和第三方许可；不要只下载单个 main.c。

v0.3.35 为数据与演出修复，继续使用 v0.3.34 的专用本体。本轮在干净源码目录重新编译 61 个 ARM9 对象及 ARM7 服务，生成 ROM 与正式本体的 SHA-256 完全一致：

`6b51ff7d32cdadd7e2df383a312346fbfa8b8cf2b117bdb4f4b58d8e1ed62902`

这是对应源码与可重建性的核验；没有据此宣称新一轮逐句实机通关。

## 安装与存档

完整包中的 `cpymo-mahoyo-fixed.nds`、`pymo`、`_nds` 合并到 SD / TF 卡根目录。保留已有 TWiLight Menu++ 或烧录卡内核，不用本项目覆盖整套启动系统。

存档与个人设置目录：`pymo/games/mahoyo_nds_full/save/`。首次运行自动创建；更新请保留自己的 save。不要删除运行必需的 nds-cache。

## 上游、许可与后续项目

- 直接上游：[Blueteemo/CPyMO](https://github.com/Blueteemo/CPyMO)，基线 nds-v1.4.0。
- CPyMO：[Strrationalism/CPyMO](https://github.com/Strrationalism/CPyMO)，Seng Jik 及贡献者。
- PyMO：[pymo/pymo](https://github.com/pymo/pymo)，chen_xin_ming 及贡献者。
- 原作：TYPE-MOON。汉化与原有贡献者署名保留。

引擎改动沿用 AGPL-3.0-or-later；上游独立工具与第三方组件保留各自许可。完整条款见源码包及 [LICENSE-CPyMO-AGPL.txt](LICENSE-CPyMO-AGPL.txt)。游戏内容与代码的许可范围分别处理。

未来通用 KRKR → NDS 标准与 AI 开发手册在 [Nietono](https://github.com/misakirere945-oss/Nietono) 单独发展，本目录记录已经完成的魔夜专用移植。
