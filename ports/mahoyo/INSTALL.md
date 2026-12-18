# 安装魔法使之夜 NDS v0.3.35

## 首次安装

1. 打开 [v0.3.35 发布页](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/mahoyo-v0.3.35)。
2. 下载全部 `mahoyo-nds-v0.3.35-complete-partXX.zip` 分包，准确数量见发布页。每个都是独立标准 ZIP，不能只下载或解压 part01。
3. 将所有分包分别解压到同一个目录，遇到文件夹选择合并。不要将这些 ZIP 拼接为一个文件，也不要把它们当作 .z01 分卷。
4. 把解压出的 `cpymo-mahoyo-fixed.nds`、`pymo` 和 `_nds` 合并复制到 SD / TF 卡根目录。
5. 保留卡上已有的 TWiLight Menu++ 或烧录卡内核。随包 `_nds` 只含魔夜预览图片，不是完整启动系统。
6. 从兼容自制程序的启动环境运行 `cpymo-mahoyo-fixed.nds`。它会直接进入魔夜，不再显示游戏列表。

建议至少预留 6 GB 空闲空间。普通 NDS / DS Lite 需要兼容烧录卡；DSi 系列可使用兼容的 TWiLight Menu++。SD 卡格式及内核要求以相应启动环境为准。

完整整合包已经包含 v0.3.35 及所需维护内容，不需要依次叠装旧补丁。请使用配套专用本体，不能换成仓库根目录通用 CPyMO 的编译产物。

## 更新与存档

更新前备份并保留 `pymo/games/mahoyo_nds_full/save/`。完整包不含个人存档、个人设置或全解锁记录，首次运行会自动创建。

`nds-cache` 是运行必需的游戏资源，不是可以随意清空的临时目录。

单独的 `mahoyo-nds-three-fixes-v0.3.35.zip` 只供已经完整安装 v0.3.34 的玩家更新最后三项修复；它不是完整游戏。

## 桌面图标与预览

本体文件名为 `cpymo-mahoyo-fixed.nds`，预览图按此名称匹配。如果更名，预览图片也必须相应更名。需要在 TWiLight Menu++ 中启用自定义游戏封面显示；其他主题或启动器的预览方式可能不同。

## 文件完整性

发布页附 `SHA256SUMS-MAHOYO-v0.3.35.txt` 及完整文件清单。下载体积或 SHA-256 不一致时，先重新下载相应分包。解压提示 CRC 错误时不要跳过该文件继续安装。

源码、构建说明与来源见 [魔夜分区首页](README.md)。
