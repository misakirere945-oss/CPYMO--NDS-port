# CPyMO NDS：引擎源码与游戏适配

本仓库整理游戏移植时使用的 **CPyMO for NDS 1.4.0** 源码，并记录 Shana 的 NDS 游戏移植与数据适配工作。

**NDS 引擎与后端由千岚之夏（Blueteemo）维护。Shana 的署名对应游戏移植、脚本与资源适配。** 代码中的原作者和版权声明继续保留。

> [Remember11 NDS 移植版](ports/remember11/) · [v0.1.6 下载](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/remember11-nds-v0.1.6)
>
> [魔法使之夜 NDS 专用分区](ports/mahoyo/) · [v0.3.35 发布页](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/mahoyo-v0.3.35)
>
> 魔夜专用源码在独立分区维护，仓库根目录继续保留原有上游基线。后续通用标准见 [Nietono](https://github.com/misakirere945-oss/Nietono)。

## 引擎来源

| 项目 | 来源与说明 |
| --- | --- |
| NDS 引擎及后端 | [Blueteemo/CPyMO](https://github.com/Blueteemo/CPyMO)，维护者：千岚之夏（Blueteemo）。 |
| 对应发行版本 | [CPyMO for NDS 1.4.0 / nds-v1.4.0](https://github.com/Blueteemo/CPyMO/releases/tag/nds-v1.4.0)。 |
| CPyMO 通用引擎 | [Strrationalism/CPyMO](https://github.com/Strrationalism/CPyMO)，Seng Jik 及贡献者。 |
| 原版 PyMO | [pymo/pymo](https://github.com/pymo/pymo)，chen_xin_ming 及贡献者。 |

对应发行提交：`807783af7ef78dca1fb1af1b0d1d1f7546d43725`。

引擎源码来自上游完整 Sources 发行包，保留其源文件、构建材料、子模块内容与第三方许可。项目首页为本仓库的来源及游戏适配说明；上游首页另存为 `UPSTREAM-README.md`。详细来源与校验信息见 `SOURCE-ORIGIN.json`。

## 源码位置

| 路径 | 内容 |
| --- | --- |
| `cpymo/` | CPyMO 通用引擎核心。 |
| `cpymo-backends/nds/source/` | NDS 平台主程序与 ARM9 后端。 |
| `cpymo-backends/nds/arm7/` | NDS ARM7 服务源码。 |
| `cpymo-backends/nds/build.py` | NDS 构建入口。 |
| `cpymo-backends/nds/README.md` | 上游 NDS 运行与构建说明。 |
| `cpymo-backends/nds/CREDITS.md` | NDS 作者及第三方许可说明。 |
| `cpymo-tool/nds-converter/` | 上游独立桌面转换助手。 |
| `stb/`、`endianness.h/` | 此源码包随附的依赖源码。 |

## 游戏适配作品

| 作品 | 目标版本 |
| --- | --- |
| [魔法使之夜 / WITCH ON THE HOLY NIGHT](ports/mahoyo/) | 魔夜专用 NDS 移植版 v0.3.35；源码、构建与下载见独立分区。 |
| [Remember11 无限轮回的时光](ports/remember11/) | Nietono 原生引擎 · [NDS v0.1.6 完整包](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/remember11-nds-v0.1.6) |
| [Ever17](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/ever17-nds-v1.0.0) | NDS CPyMO 游戏数据适配。 |
| [寒蝉鸣泣之时·出题篇](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/higurashi-both-arcs-nds-v1.0.0) | NDS CPyMO 游戏数据适配。 |
| [寒蝉鸣泣之时·解题篇](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/higurashi-both-arcs-nds-v1.0.0) | NDS CPyMO 游戏数据适配。 |

游戏适配工作涉及脚本转换、素材处理、界面排版、音视频处理和兼容问题修复。具体修改与验证情况以各游戏版本的说明为准，不代表所有 PyMO 游戏均已完成兼容验证。

每部作品使用独立 Release，配套分卷和安装说明放在同一版本下。游戏数据包与引擎源码分别维护；公开附件以具备相应分发授权的内容为限。

## 构建 NDS 引擎

以下入口来自对应版本的上游构建说明。本次源码整理完成了来源与文件完整性核对，未重新编译 ROM 或进行新一轮实机测试。

需要 Python 3.10+ 与匹配的 devkitPro NDS 工具链。上游记录的环境为 devkitARM r68 / GCC 16.1、Calico 1.2.0、libnds 2.0.2、libfat-nds 2.1.0-4、Maxmod 2.1.0、ndstool 2.3.1。具体要求请同时阅读 [NDS 后端文档](cpymo-backends/nds/README.md)。

在源码根目录执行：

```sh
export DEVKITPRO=/opt/devkitpro
python3 cpymo-backends/nds/build.py
```

Windows PowerShell 示例：

```powershell
$env:DEVKITPRO = 'C:/devkitPro'
py -3 cpymo-backends/nds/build.py
```

输出为 `cpymo-backends/nds/engine.nds`，构建记录保存在该后端的 `build-records/` 中。

此整理包已包含 NDS 构建使用的 `stb` 和 `endianness.h` 内容。直接解压该包时，不需要在无 Git 历史的目录中执行子模块初始化；从上游 Git 仓库克隆时，按上游文档初始化相应子模块。

## 运行与安装

使用与游戏数据相匹配的 NDS 引擎程序和已转换的数据。通过能够启动 NDS 自制程序的环境运行 `cpymo-nds.nds`。

游戏通常放在 `/pymo/games/` 下，每部使用独立目录，目录内应直接包含 `gameconfig.txt`。数据包带有 `nds-cache` 时需完整保留。

复制文件时保留已有烧录卡内核和用户存档。不同游戏分别使用各自的目录；具体按对应版本的安装说明操作。

## 问题反馈

欢迎通过 Issues 反馈游戏适配问题。请提供引擎版本、游戏数据版本、设备及启动环境、复现步骤、报错或截图。尽量使用最小测试脚本或自制素材说明问题。

涉及上游引擎的问题，请保留所用提交编号，便于对照上游实现定位。

## 署名

| 分工 | 署名 |
| --- | --- |
| NDS 引擎与后端 | 千岚之夏（Blueteemo）及相应贡献者 |
| CPyMO 通用引擎 | Seng Jik / Strrationalism 及贡献者 |
| 原版 PyMO | chen_xin_ming 及贡献者 |
| 本仓库游戏移植与脚本、资源适配 | Shana |
| 游戏测试与问题反馈 | 黑漆漆的炸弹魔 |

## 许可证

CPyMO 引擎及 NDS 后端沿用上游 **AGPL-3.0-or-later**；完整条款见 [LICENSE](LICENSE)，来源说明见 [NOTICE.md](NOTICE.md)。请保留源文件头中的原有许可与版权信息。

上游独立桌面转换助手采用 MIT，见其目录内的 `LICENSE-MIT.txt`。字体、解码器及其他第三方组件保留各自许可证；根目录协议不替代这些组件的授权。

分发修改后的引擎或可执行程序时，应按相应许可证保留声明并提供对应源码。AGPL 还规定了通过网络向用户提供修改版交互服务时的相关源码提供要求。具体权利义务以许可证全文为准。

引擎代码的许可不授予原作游戏剧情、图片、音乐、语音或商标的使用与分发权。
