# 魔法使之夜 NDS 专用移植版 v0.3.35

**WITCH ON THE HOLY NIGHT / Mahoyo**

上屏呈现场景与演出，下屏阅读正文。本版整理为可直接安装的完整整合包，并公开专用本体对应源码、转换工具与构建说明。

## 下载选择

- **首次安装：下载 complete.zip.001 至 complete.zip.008，8 个分卷全部需要。** 已整合采用过的维护补丁和 v0.3.35，不需要依次叠装旧补丁。
- 开发者：`mahoyo-nds-v0.3.35-source.zip` 是完整专用引擎、构建输入、第三方许可和转换 / 修复配方。它不包含 SDK 或原作素材。
- 本页仅保留 **8 卷完整总包和专用源码包**。游戏玩家只需下载8卷总包；配套本体、最终修复内容与预览图均已整合，无须另外下载。

### 完整总包分卷

**这是同一个完整 ZIP 总包的8个分卷。全部放在同一个文件夹，用7-Zip或WinRAR只解压 `.zip.001`，软件会自动读取后续分卷；不要分别解压后续分卷。**

| 分卷 | 大小 |
| --- | --- |
| `mahoyo-nds-v0.3.35-complete.zip.001` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.002` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.003` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.004` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.005` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.006` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.007` | 419.43 MB |
| `mahoyo-nds-v0.3.35-complete.zip.008` | 228.51 MB |

完整总包分卷合计 **3.16 GB**，解压约 **4.46 GB**，建议至少预留 6 GB 空闲空间。

## 安装

1. 下载齐8个分卷，放到同一个文件夹；用7-Zip或WinRAR只解压 `.zip.001`，软件会自动读取后续分卷。
2. 把 `cpymo-mahoyo-fixed.nds`、`pymo`、`_nds` 合并复制到 SD / TF 卡根目录。
3. 保留已有 TWiLight Menu++ 或烧录卡内核。随包 `_nds` 只含魔夜桌面预览图。
4. 在兼容 NDS 自制程序的环境中启动 `cpymo-mahoyo-fixed.nds`，直接进入魔夜。

普通 NDS / DS Lite 需要兼容烧录卡；DSi 系列可使用兼容的 TWiLight Menu++。**请使用本发布配套的魔夜专用本体。**

包内没有个人存档、个人设置或全解锁记录；首次运行自动创建。更新请备份并保留 `pymo/games/mahoyo_nds_full/save/`，不要删除运行必需的 `nds-cache`。

## 双屏与功能

- 固定双屏阅读；正文与场景分开显示。
- 原作风格标题、章节结束菜单、书架、游戏内菜单、设置和图形存读档。
- 书架按进度解锁，点选已解锁书目后直接阅读。
- CG / 背景与音乐鉴赏、可保存设置、存档缩略图及文字预览、对话历史。
- 蓝色触摸波纹与菜单操作音。
- OP / ED 固定署名段下屏同步；滚动字幕不重复显示。
- 人物桌面图标和 TWiLight Menu++ 预览图。

场景内容以 256×144 嵌入 256×192 画布；复杂演出采用离线合成与分段帧率配置，以掌机运行体验为目标，不宣称 PC 原版画质与帧率。

## 最后维护修复

v0.3.35 统一鉴赏菜单字形与字号；恢复结尾树林的原作背景动作、缩放、插值和淡出；保留原作放大眼睛闪现，修正对应透明度过渡。两段动画保留原有时间戳、时长、循环和转场。本维护版继续沿用 v0.3.34 的专用本体与存档格式。

## 核验与源码

本轮完整包核对 7,745 份剧本、11,138 段被引用动画、贴图 / 音频 / 鉴赏引用及正文大小字形，未发现缺项；衔接后的完整 ZIP 内全部文件通过 CRC 校验。没有把这些主机检查当作新一轮逐句实机通关。

专用本体对应源码此前已从干净目录重新编译，生成 ROM 与正式本体 SHA-256 完全一致：

`6b51ff7d32cdadd7e2df383a312346fbfa8b8cf2b117bdb4f4b58d8e1ed62902`

[魔夜分区、在线源码与构建说明](https://github.com/misakirere945-oss/CPYMO--NDS-port/tree/main/ports/mahoyo) · [总包分卷与源码 SHA-256 校验表](https://github.com/misakirere945-oss/CPYMO--NDS-port/blob/main/ports/mahoyo/SHA256SUMS-MAHOYO-v0.3.35.txt)

## 署名与来源

原作：TYPE-MOON。游戏移植与专用适配：Shanaᴱᵛᵉʳ¹⁷（游戏内署名 Shana）。测试与问题反馈、特别感谢：黑漆漆的炸弹魔。

**直接上游：[NDS CPyMO（千岚之夏／Blueteemo）](https://github.com/Blueteemo/CPyMO)**。CPyMO：Seng Jik / Strrationalism 及贡献者；PyMO：chen_xin_ming 及贡献者。保留汉化与第三方原有署名。

引擎及派生改动沿用 AGPL-3.0-or-later；其他组件保留各自许可，见源码包与 LICENSES。游戏内容与代码许可范围分别处理。
