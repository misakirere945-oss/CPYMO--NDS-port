# 魔夜专用本体与源码构建

## 对应版本

游戏维护版 v0.3.35；专用引擎版本 `1.4.0-mahoyo.25-gallery-ed`。v0.3.35 没有替换本体或改变存档格式。

完整源码包的 `engine-source/` 是可编译的专用源码根目录，包含 NDS 后端、ARM7、CPyMO 核心、stb、endianness.h、字体输入与解码器来源、许可证。

## 重建 NDS 本体

要求 Python 3.10+ 和 devkitPro NDS 开发环境。已验证的工具链为 devkitARM r68 / GCC 16.1、Calico 1.2.0、libnds 2.0.2、libfat-nds 2.1.0-4、Maxmod 2.1.0、ndstool 2.3.1。使用匹配环境；SDK 不随源码重新捆绑。

解压完整源码 ZIP，进入其中 `engine-source`：

```sh
export DEVKITPRO=/opt/devkitpro
python3 cpymo-backends/nds/build.py
```

Windows PowerShell：

```powershell
$env:DEVKITPRO = 'C:/devkitPro'
py -3 cpymo-backends/nds/build.py
```

输出：`cpymo-backends/nds/engine.nds`。复制后命名为 `cpymo-mahoyo-fixed.nds`，放在 SD 卡根目录。游戏数据必须与此专用版匹配，目录为 `/pymo/games/mahoyo_nds_full/`。

本轮干净目录构建与正式本体逐字节一致，详见 BUILD-VERIFICATION.json。源码 ZIP 包含构建所需的字体源；首次构建会自动生成 UI 字形表。无须先下载商业游戏即可编译本体，但运行正文需要对应数据。

不要用 `--dsi-experiment` 或 `--no-ripple` 生成的实验产物替代正式本体。源码根目录的旧版多平台 README、旧发布记录属于上游历史，不表示本轮对所有平台进行过验收。

## 转换与修复配方

完整源码 ZIP 的 `workspace-recipes/` 保留本项目转换、离线合成、质量修复和测试配方的相对目录关系。`tools/` 中的快照只是常用入口，完整版本在源码 ZIP。

这些是既有魔夜专用生产配方，仍依赖原作可读资源、先前生成的中间 IR、旧资源包、字体及外部工具；部分路径和阶段参数保留历史状态。**它们不是全新环境的一键 KRKR 转换器**。不要把主机流程检查误报为 NDS 实机验收。

常见主机依赖包括 Pillow、NumPy、lz4、ffmpeg 和原生 C 编译器；最终插值核对脚本还使用 Unicorn。v0.3.35 的 equations35.py 需要用户本地原作 Equations.dll 及反汇编输入，原 DLL 不附在源码包中。

`mahoyo-v0335/build35.py` 保留最终树林与眼睛透明度修复算法，`mahoyo-v0335/common35.py` 记录跨阶段输入关系。原作 KS / TJS、DLL、SDK、模拟器二进制、游戏资源和个人存档均不混入源码 ZIP；游戏发行资源单独维护。

## 来源与许可证

直接上游 NDS CPyMO：千岚之夏（Blueteemo）。核心 CPyMO：Seng Jik 及贡献者。引擎与派生改动沿用 AGPL-3.0-or-later；各上游工具、字体、解码器按其目录中的原许可处理。请保留所有文件头与第三方许可证。
