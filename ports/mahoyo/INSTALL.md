# 安装魔法使之夜 NDS v0.3.35

## 首次安装

1. 在[发布页](https://github.com/misakirere945-oss/CPYMO--NDS-port/releases/tag/mahoyo-v0.3.35)下载 `mahoyo-nds-v0.3.35-complete.zip.001` 到 `.008`，8个分卷必须全部下载。
2. 将8个分卷放到同一个文件夹，保持原文件名。
3. 用支持分卷的7-Zip或WinRAR只打开并解压 `.zip.001`；解压软件会自动读取后续分卷。不需要分别解压后续卷，也不需要手工合并。
4. 将解压出的 `cpymo-mahoyo-fixed.nds`、`pymo`、`_nds` 合并复制到SD / TF卡根目录。
5. 保留已有TWiLight Menu++或烧录卡内核，随包 `_nds` 只含魔夜预览图。启动配套 `cpymo-mahoyo-fixed.nds` 即可直接进入魔夜。

完整总包分卷合计约3.16 GB，解压约4.46 GB，建议至少预留6 GB空闲空间。已整合所需维护内容和v0.3.35，无须叠装历次补丁。

普通NDS / DS Lite需要兼容烧录卡；DSi系列可使用兼容的TWiLight Menu++。请使用配套魔夜专用本体，不能换成通用CPyMO。

## 更新与存档

更新前备份并保留 `pymo/games/mahoyo_nds_full/save/`。包内不含个人存档、设置或全解锁记录，首次运行自动创建。

`nds-cache` 是必需游戏资源，不要删除。单独的 `mahoyo-nds-three-fixes-v0.3.35.zip` 只供已经完整安装v0.3.34的玩家更新，它不是完整游戏。

## 图标与封面

启动器名为 `cpymo-mahoyo-fixed.nds`，预览图按此名称匹配。若更名，预览图也需对应更名；TWiLight Menu++中需启用自定义封面显示。

下载校验见 `SHA256SUMS-MAHOYO-v0.3.35.txt`，完整成员清单见 `mahoyo-nds-v0.3.35-manifest.json`。提示缺卷或CRC错误时先补齐或重新下载对应分卷。

源码、构建与来源见[魔夜分区首页](README.md)。
