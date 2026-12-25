# 地平线4扳机震动mod（Xbox series手柄）

给 **Steam 版《极限竞速：地平线4》** 恢复 Xbox 手柄脉冲扳机震动的 `xinput1_3.dll` 文件整理。

> 本仓库只是整理与转载，不是原创作者。原项目与许可信息见文末。

## 文件

- `xinput1_3.dll` — 直接放进游戏目录使用（full-detail 版）。
- `LICENSE` — 原作者 MIT 许可证。
- `SHA256.txt` — 文件校验值。

文件大小：184,320 字节

SHA-256：

```text
804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304
```

## 它解决什么问题

Steam 版 FH4 会把左右扳机震动信号丢掉，只保留两个握把马达；所以 Xbox 手柄的脉冲扳机在原版 Steam 版里不震动。这个代理 DLL 会拦截游戏的 XInput 调用，取出游戏已经算好的左右扳机震动值，再通过 Windows.Gaming.Input (WGI) 发给 Xbox 手柄。

本仓库选用的是 **full-detail** 版：WGI 正常时，它会跳过原来的 `XInputSetState`，四个通道全部由 WGI 下发。safe 版会继续调用原 XInput，源码注释认为这可能会马上覆盖 WGI 的四通道状态；在这次测试里 full-detail 的右侧油门扳机震感明显好于 safe 版。

## 适用与实测

- Steam 版 Forza Horizon 4（AppID 1293830），游戏程序版本 1.478.564.0。
- Xbox Series / Xbox One 手柄。本次实测用 Xbox Series 无线手柄（蓝牙），在 Windows 11。
- Microsoft Store / Xbox 版本原生支持扳机震动，不需要这个文件。
- 其他手柄、其他游戏版本未验证。
- 使用反馈：safe 版下右侧油门扳机明显比左侧刹车弱；换用本仓库的 full-detail 版后效果很好。

## 安装

1. 退出游戏。
2. 把 `xinput1_3.dll` 复制到 FH4 游戏目录，和 `ForzaHorizon4.exe` 放在同一层：

   ```text
   ...\steamapps\common\ForzaHorizon4\
   ```

3. 启动游戏即可，不需要安装器，也不用改游戏设置或手柄设置。

该目录原来若已有 `xinput1_3.dll`，请先备份。目录里不要同时放 safe 和 full-detail 两个版本，因为游戏只认文件名 `xinput1_3.dll`。

## 卸载

退出游戏后，删除游戏目录里的 `xinput1_3.dll` 即可。

## 说明与风险

- 只影响《极限竞速：地平线4》这个游戏进程发往手柄的震动指令；不改手柄固件、配对、按键映射或校准，不改系统里的 `xinput1_3.dll`。
- 它会代理本游戏的 XInput 调用（full-detail 已跳过 IAT 重写），所以游戏更新后可能失效。
- 文件没有数字签名。项目 README 原话提醒：在线使用风险自负。
- 请保留原版文件备份；因为版本差异或其它软件冲突导致的问题，需要自行回退测试。

## 来源与致谢

- 直接来源（full-detail 文件与补丁）：<https://github.com/ribai303/FH4-WGI>，固定提交 `d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4`。
  - 原始文件名：`xinput1_3.wgi-full-detail.dll`，这里仅重命名为 `xinput1_3.dll`，字节未改。
  - 逐字节文件：<https://github.com/ribai303/FH4-WGI/blob/d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4/xinput1_3.wgi-full-detail.dll>
- 上游原始项目：<https://github.com/ufsemmc/FH4TriggerRestore>（v1.0.1 发布文件 SHA-256 为 `EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423`）。
- 将上游 v1.0.1 的 `xinput1_3.dll` 按 ribai303 仓库 `tools/build-diagnostic-variants.ps1` 的 full-detail 规则处理后，得到本文件的哈希 `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304`。
- 许可证：MIT，Copyright (c) 2026 CTY。详见 `LICENSE`。
