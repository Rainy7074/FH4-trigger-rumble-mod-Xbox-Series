# FH4 扳机震动 Mod v1.1.0（工程化归档）

**给普通玩家：包内 `xinput1_3.dll` 仍是最初转载的 full-detail 版本，字节未改：**

- 大小：184,320 字节
- SHA-256：`804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304`

v1.1.0 不是新的震动算法，也没有重置原发布 DLL。这个版本补上的是可编译源码、构建/测试、来源验证、双语文档和发布归档。

## 安装（Steam 版）

1. 退出游戏。
2. 在游戏目录中备份已有的 `xinput1_3.dll`（若有）。
3. 把包内 `xinput1_3.dll` 复制到 `ForzaHorizon4.exe` 同层，例如 `...\steamapps\common\ForzaHorizon4\`。
4. 启动游戏。兼容性仍限于 Steam 版和 Xbox One / Xbox Series 手柄；详细说明与风险见包内 README。

卸载：退出游戏，删除游戏目录的 `xinput1_3.dll`；如有备份则还原。

## 本版本包含

- 逐字节保留的 full-detail 玩家 DLL（仅此文件供安装）；
- 中英文 README、更新日志和第三方来源声明；
- 原始 LICENSE 与版权声明；
- 包内 `SHA256SUMS.txt`。

源码、测试、`build.bat`、GitHub Actions 和 PE/溯源检查在仓库中，不在玩家 DLL 包里。请在仓库 Release 页面或 Actions 页面查看验证记录；源码构建不等于已做过游戏内验证的玩家版本。

## 来源与许可

核心实现来自 [ufsemmc/FH4TriggerRestore](https://github.com/ufsemmc/FH4TriggerRestore)（`Copyright (c) 2026 CTY`，MIT）；直接变体来自 [ribai303/FH4-WGI](https://github.com/ribai303/FH4-WGI) 的固定提交 `d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4`。本仓库不是原创作者，只做整理、工程化验证和发行归档。许可证原文见包内 `LICENSE`。

## 风险

未签名 DLL，会代理游戏进程内的 XInput 调用；在线使用风险自负。保留原文件以便回滚。没有进行本次游戏内扳机震动实测；不要将 CI 的源码构建产物直接当成已验证替代品。
