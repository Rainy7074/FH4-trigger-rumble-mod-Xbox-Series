# FH4 扳机震动 Mod（Xbox Series / Xbox One · Steam）

简体中文 | [English](README_EN.md)

[![Build and verify](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Release: v1.1.0](https://img.shields.io/badge/release-v1.1.0-brightgreen)](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/tag/v1.1.0)

> **来源声明：这不是原创 Mod。** 核心代码来自 [ufsemmc/FH4TriggerRestore](https://github.com/ufsemmc/FH4TriggerRestore)（版权声明为 `Copyright (c) 2026 CTY`），当前 full-detail 变体来自 [ribai303/FH4-WGI](https://github.com/ribai303/FH4-WGI)。本仓库只做整理、工程化验证与发行归档；完整出处见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

这是一个给 **Steam 版《极限竞速：地平线4》**（Forza Horizon 4）恢复 **Xbox One / Xbox Series 手柄左右独立扳机震动** 的 `xinput1_3.dll` 代理 Mod。它解决的是游戏算出四路震动、而 Steam 版的 XInput 1.3 只能提交两路握把马达的问题。

**普通玩家**：下载 [v1.1.0 发布包](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/download/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip)，或直接使用仓库根目录的 `xinput1_3.dll`。**v1.1.0 的玩家 DLL 与最初转载的 full-detail DLL 逐字节相同**；本次升级补的是源码、构建、测试和文档，不是新的震动实现。

## 目录

- [当前状态](#当前状态)
- [功能](#功能)
- [工作原理](#工作原理)
- [支持的手柄与游戏版本](#支持的手柄与游戏版本)
- [安装与卸载](#安装与卸载)
- [校验与编译](#校验与编译)
- [项目结构](#项目结构)
- [测试与验证](#测试与验证)
- [常见问题](#常见问题)
- [已知问题与限制](#已知问题与限制)
- [风险提示](#风险提示)
- [上游项目与致谢](#上游项目与致谢)
- [版本更新记录](#版本更新记录)
- [许可](#许可)

## 当前状态

| 项目 | 值 |
| --- | --- |
| 目标游戏 | Steam《极限竞速：地平线4》，AppID `1293830` |
| 推荐变体 | **full-detail**：只用 WGI 后端，WGI 健康时不再调用原 `XInputSetState` |
| 玩家 DLL | [xinput1_3.dll](xinput1_3.dll)，184,320 字节 |
| DLL SHA-256 | `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304` |
| 对应上游 | `ribai303/FH4-WGI@d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4` |
| 工程版本 | `v1.1.0`（玩家二进制未变；见 [CHANGELOG.md](CHANGELOG.md)） |
| 许可证 | MIT，原版权 `Copyright (c) 2026 CTY`（见 [LICENSE](LICENSE)） |

## 功能

- 通过同目录 `xinput1_3.dll` 代理游戏的 XInput 1.3 调用；保留原有 XInput 函数的导出与调用转发。
- 读取游戏已经计算好的左、右扳机震动强度，通过 Windows.Gaming.Input（WGI）送到 Xbox 手柄的 `LeftTrigger` / `RightTrigger` 通道。
- 同时把原有的左右握把马达数据（`lowFreq` / `highFreq`）交给 WGI，保持四通道一致输出。
- full-detail 配置下，只有 WGI 正常、且本帧通过了原生调用签名与数值校验时才跳过原 XInput；数据异常、调用者不匹配或 WGI 不可用时回退到原 XInput。
- 不改手柄固件、配对、按键映射、校准，不改系统目录里的 `xinput1_3.dll`，也没有安装器或注册表项。

## 工作原理

```text
ForzaHorizon4.exe（Steam）
  └─ XInput 1.3 导入 → 游戏目录\xinput1_3.dll（本代理）
       ├─ 读取 XInput 调用中的原握把数据
       ├─ 校验原生包装器签名 + 读取 12 字节 NativeHaptics（握把×2 + 扳机×2）
       ├─ HapticsSubmit → 后台线程（默认 120 Hz）→ Windows.Gaming.Input
       └─ 回退或 WGI 不可用 → System32\xinput1_3.dll 的原 XInput
```

1. **代理加载。** Windows 在游戏目录找到 `xinput1_3.dll`，游戏导入的 XInput 调用先进入代理。代理用完整系统路径加载真正的 `%SystemRoot%\System32\xinput1_3.dll`，按名字或序号转发 `GetState`、`SetState`、`GetCapabilities` 等导出。
2. **读取被丢弃的通道。** 游戏每帧构造一个 12 字节的原生震动块：两个 `uint16` 握把值和两个 `float` 扳机值（0–1）。Steam 用的 XInput 1.3 API 只留下前两个值。代理检查调用返回地址处的 33 字节原生包装器签名，并检查握把字段与真实 `XINPUT_VIBRATION` 一致、两个扳机值在 `[0,1]` 内，才把完整块交给震动线程；否则不接管该次调用。
3. **发送四通道。** 后台线程把已打包的握把、扳机和缩放参数（默认均为 1，不改变原数据）组成 `GamepadVibration`：`LeftMotor`、`RightMotor`、`LeftTrigger`、`RightTrigger`，调用 WGI `Gamepad.Vibration()`。只有一个 WGI 手柄时映射到索引 0，否则使用 XInput 槽位索引（`forcePadIndex` 默认 -1）。
4. **full-detail 的关键取舍。** `Config::backend = 2` 只启用 WGI，不初始化 GameInput；`Config::suppressXInput = true`。当 WGI 健康时，`XInputSetState` 不再继续调用系统 XInput，避免它用两通道马达状态覆盖 WGI 的四通道状态。`safe` 变体会继续调用原 XInput，本仓库不发布它。
5. **不重写 IAT。** 当前源码来自 ribai303 的 no-IAT 版本：`InitThread` 不调用 `RedirectIatScan()`，以避免改写主程序 IAT 在比赛动作切换时触发完整性检查。`iatredirect.cpp` 与实际派发函数 `Direct_*` 仍保留编译并被回归测试覆盖，但不会由初始化线程主动改写游戏 IAT。
6. **兼容性回退。** 代理保留上游的签名白名单和数值安全检查。签名不匹配、指针不可读、`NaN`/越界、DLL 卸载或 WGI 无可用手柄时，代码走回退路径；因此游戏更新后可能失去扳机震动，但不会凭空把任意 `XInputSetState` 调用当成四通道块。

接口面（固定 x64 导出）见 [src/xinput1_3.def](src/xinput1_3.def)：具名序号 `@2`–`@8`，以及 NONAME 的 `@100`–`@103`。

## 支持的手柄与游戏版本

| 项目 | 结论 |
| --- | --- |
| 游戏 | Steam 版 Forza Horizon 4（AppID `1293830`） |
| 有实测记录的游戏程序 | `1.478.564.0`，Windows 11 x64 |
| 有实测记录的手柄 | Xbox Series 无线手柄（蓝牙，Windows 11）；来自旧版 README/本地安装记录 |
| 上游声明支持 | Xbox One / Xbox Series 手柄；其他 Xbox 型号或其他手柄未验证 |
| Microsoft Store / Xbox 版 | 上游说明这些版本不需要此 Mod；本仓库未测试 |
| 其他游戏、其他游戏版本、Windows 版本、其他手柄 | **未验证**；不要假定通用 |

注意：这里“有实测记录”是仓库原有记录，不是本次 CI 或本次维护者重新做的硬件测试。扳机震动依赖手柄是否有独立扳机马达；没有该硬件的手柄只能得到普通握把震动。

## 安装与卸载

### 安装（full-detail）

1. **完全退出游戏**。
2. 找到 Steam 库里的游戏目录（和 `ForzaHorizon4.exe` 同层），例如：`...\steamapps\common\ForzaHorizon4\`。Steam 库可以在任意盘。
3. 如果该目录原来已有 `xinput1_3.dll`，先把它**移到游戏目录之外**保存；不要覆盖未知文件。
4. 把本仓库根目录的 [xinput1_3.dll](xinput1_3.dll)（或 [v1.1.0 发布包](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/download/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip) 里的同名文件）复制到游戏目录，确认它和 `ForzaHorizon4.exe` 同层。
5. 启动游戏即可；不需要安装器、管理员权限、注册表修改或更改手柄设置。

游戏目录只能有一个名为 `xinput1_3.dll` 的代理。不要同时放 safe、full-detail 或从网上随便下载的变体。安装前建议先按[校验与编译](#校验与编译)核对 SHA-256。

### 卸载 / 回滚

1. 退出游戏。
2. 删除游戏目录中的 `xinput1_3.dll`。若安装前备份过原文件，把备份放回原位。
3. 需要时可让 Steam 验证文件完整性。此 Mod 不写注册表、不改系统 DLL、不改手柄固件，因此无需其他清理。

## 校验与编译

### 校验现有 DLL

预期 SHA-256：

```text
804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304  xinput1_3.dll
```

PowerShell 校验：

```powershell
(Get-FileHash -Algorithm SHA256 -LiteralPath '.\xinput1_3.dll').Hash
```

`SHA256.txt` 同时记录根目录 DLL、发布包和发布相关文件的哈希；`releases/v1.1.0/SHA256SUMS.txt` 是发布包内的校验清单。根目录原来的单行哈希在 [releases/v1.0.0/SHA256.txt](releases/v1.0.0/SHA256.txt) 中原样保存。

### 编译条件

- Windows 10/11 x64。
- **Visual Studio 2022**，安装“使用 C++ 的桌面开发（Desktop development with C++）”工作负载，包含 MSVC v143 工具集、C++/WinRT 头文件和 Windows 10/11 SDK。
- 构建用到 C++20、`Windows.Foundation`、`Windows.Gaming.Input` 和 `WindowsApp.lib`；不需要单独安装 GameInput SDK。

在仓库根目录的普通命令提示符或 PowerShell 中：

```bat
build.bat
tests\run.bat
```

`build.bat` 会用 `vswhere`/`VsDevCmd` 自动定位 x64 工具链，输出 `build\xinput1_3.dll` 并打印 SHA-256。**它不会覆盖根目录的玩家发布物**，也不自动打包。`tests\run.bat` 把测试中间文件写到 `obj\tests\`。构建目录均被 `.gitignore` 忽略。

可选静态检查（需要 Python 3.10+）：

```powershell
python -m pip install -r tools\requirements.txt
python tools\verify_pe.py xinput1_3.dll --expected-sha256 804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304 --expected-size 184320
python tools\verify_pe.py build\xinput1_3.dll
```

`tools\verify_pe.py` 检查 PE32+/x64、DLL 标志、NX/DYNAMIC_BASE、导出名称与序号、导入模块是否为预期 Windows 系统模块，以及是否带 Authenticode 证书。源码构建与原始 DLL 的 SHA-256 不同是允许的，但**不能因此直接把它当成已验证的玩家替代品**。

### 溯源与差异

`tools\verify_provenance.py` 可核对原始发布 DLL 与 ufsemmc v1.0.1 的 6 字节补丁差异，并比较新编译产物：

```powershell
# 先从 ufsemmc/FH4TriggerRestore v1.0.1 下载 xinput1_3.dll 到 upstream-v1.0.1.dll
python tools\verify_provenance.py --published xinput1_3.dll --upstream-v101 upstream-v1.0.1.dll --source-build build\xinput1_3.dll
```

也可以在下载 v1.0.1 资产后运行 `tools\build-diagnostic-variants.ps1` 复现 full-detail 文件。补丁的偏移和含义、以及源码默认 `backend=2` 的对齐，见 [PATCH_NOTES.md](PATCH_NOTES.md)。

### GitHub Actions

[`.github/workflows/build.yml`](.github/workflows/build.yml) 在 `windows-2022` 运行器上使用 Visual Studio 2022 构建、运行回归测试、执行 PE 与溯源校验，并上传源码构建产物和 JSON 报告。最近一次实际结果和编译器版本见 [docs/VERIFICATION.md](docs/VERIFICATION.md)；最新状态以仓库的 [Actions 页面](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml) 为准。

## 项目结构

```text
.
├─ .github/workflows/build.yml   Windows 构建、测试、验证、产物上传
├─ src/                           真正的 C++ 源码和 xinput1_3.def
├─ tests/                         原生回归测试（无硬件桩）
├─ tools/                         PE/哈希/溯源脚本与上游补丁工具
├─ docs/AUDIT.md                  审查依据和上游比较
├─ docs/VERIFICATION.md           本次实际构建与验证结果
├─ releases/v1.0.0/               最初 4 文件快照（原样备份）
├─ releases/v1.1.0/               玩家 ZIP 包、Release Notes、校验清单
├─ build.bat                      一键编译到 build\xinput1_3.dll
├─ xinput1_3.dll                  原始、可用的 full-detail DLL（未改字节）
└─ README.md / README_EN.md       中英文说明
```

上游把唯一的实现头文件 `proxy.h` 与 `.cpp` 放在 `src/`；这个项目没有对外 SDK 头文件，所以**没有为了目录好看而创建空的 `include/`**。

## 测试与验证

- **原生回归测试**：`tests/proxy_tests.cpp` 与 `tests/test_runner.cpp` 从生产源码构建测试代理，验证数据校验、指针不可读时的异常安全回退、WGI 不可用时回退、DLL 加载/卸载后 IAT 行为、第三方 hook 不被覆盖等；不初始化真实 WGI、不会向物理手柄发震动。
- **PE 静态检查**：`tools/verify_pe.py` 确认 x64、导出序号和依赖。
- **溯源检查**：验证已发布根目录 DLL 就是上游 v1.0.1 加 6 字节 full-detail 补丁的结果。
- **重新编译比较**：CI 分别记录新构建和已发布 DLL 的哈希，统计差异字节，不会把新构建直接替换发布物。
- **未做的验证**：本次没有启动游戏，没有连接真实手柄，也没有通过实体扳机马达验收。`Haptics` 线程与 WGI 输出在测试里是桩。游戏版本与硬件兼容性仍沿用原有记录，等待真实用户反馈。

完整证据见 [docs/VERIFICATION.md](docs/VERIFICATION.md) 与 [docs/AUDIT.md](docs/AUDIT.md)。

## 常见问题

**Q：复制后没有扳机震动？**
先检查 DLL 是否真的在 `ForzaHorizon4.exe` 同层，文件名是否被系统隐藏成 `xinput1_3.dll.dll`，哈希是否正确；再检查游戏版本、手柄是否支持独立扳机马达，以及其他 Mod 是否占用同名 DLL。可先完全移除本 DLL，确认原来握把震动正常。

**Q：会不会影响按键、摇杆和普通握把震动？**
不做按键重映射。普通握把数据在 full-detail 中由 WGI 一起发送；WGI 不可用或签名不匹配时应回退到系统 XInput。没有硬件实测时不能保证所有游戏状态都完美。

**Q：safe 和 full-detail 有什么区别？**
full-detail 在 WGI 健康时完全不调用系统 `XInputSetState`，把四个通道都交给 WGI；safe 会继续调用系统 XInput，可能立即覆盖 WGI 状态。本仓库只发布 full-detail。

**Q：Microsoft Store/Xbox 版可以用吗？**
不需要。此仓库面向 Steam 版；Microsoft Store/Xbox 版本据上游说明原生支持扳机震动，本仓库未另行测试。

**Q：游戏更新后还能用吗？**
未验证。代理依赖游戏原生包装器的指令签名与 12 字节数据布局；签名不匹配时会回退到系统 XInput。如果更新后无效果、报错或异常，退出游戏并删除 DLL。

**Q：为什么我重新编译的 DLL 哈希和发布 DLL 不同？**
发布 DLL 是上游 v1.0.1 的二进制补丁；重新编译使用新的工具链/时间戳。逻辑一致不等于逐字节一致。在游戏内验证之前请用根目录的已发布 DLL。

**Q：这个 DLL 安全吗？为什么杀毒软件可能报？**
它是没有数字签名、会代理进程内 XInput 调用的原生 DLL；杀毒软件可能因行为或未签名而报警。不要为此关闭防护。请核对 SHA-256、阅读源码或自行编译；本次静态检查不是绝对安全保证。

**Q：会不会改系统、注册表或手柄固件？**
不会。它只加载到放置了此 DLL 的游戏进程，并加载 System32 的原版 XInput；不改系统目录，不写注册表，不改手柄固件。

**Q：多个手柄怎么办？**
WGI 只有一个手柄时映射到 0，否则用 XInput 槽位索引；该映射未做多手柄实测。`forcePadIndex` 是源码配置项，没有设置界面。

## 已知问题与限制

- 本次工程升级没有重新做游戏内验证；记录中的游戏版本和 Xbox Series 蓝牙环境属于旧 README/本地安装记录。
- 重新编译出的 DLL 与原始发布 DLL 不保证逐字节一致；发布包内只放原始 DLL 的归档。
- 只构建 x64 Windows；不支持 x86 或 ARM64。
- full-detail 使用 WGI；GameInput 代码仍在源码里但不启用。WGI 不可用时回退到系统 XInput，扳机会再次丢失。
- 原生包装器签名和 12 字节原生结构是上游逆向出的游戏内部细节；不同游戏版本或其他游戏不保证匹配。
- Worker 线程可能在游戏进程退出时被 `detach` 后结束；如果在进程内强制 `FreeLibrary`，理论上存在卸载竞态。为不改变原行为，本次没有修改该生命周期代码。
- 没有日志、诊断面板或可按游戏切换的配置界面；`Config` 是编译期默认全局配置。
- 单手柄/多手柄的 WGI 索引映射、蓝牙与有线、休眠/重连都未在此次重新验证。

## 风险提示

- **未签名第三方 DLL**：只从本仓库 Release 或自己编译/核对哈希的副本使用。
- **在线使用风险自负**：它改变游戏进程内的 XInput 调用路径，可能触发反作弊/完整性检查或造成账号风险；原项目也明确提醒在线使用风险自负。
- **先备份、可回滚**：安装前保存原文件；出现崩溃、输入异常或其他问题时，退出游戏后删除游戏目录的 `xinput1_3.dll`。
- **不要修改原发布物**：根目录 `xinput1_3.dll` 是本次升级前的可用版本，必须保持 SHA-256 `804E…E304`。未经验证的新编译结果不是发布替代品。
- **不提供安全性或兼容性担保**：静态检查、哈希和回归测试不能证明在所有机器/游戏版本上安全无崩溃。

## 上游项目与致谢

- **[ufsemmc/FH4TriggerRestore](https://github.com/ufsemmc/FH4TriggerRestore)** — 原始实现与真实 C++ 源码；v1.0.1（`0bd4552`），许可版权 `Copyright (c) 2026 CTY`。感谢原作者公开源代码和测试。
- **[ribai303/FH4-WGI](https://github.com/ribai303/FH4-WGI)** — no-IAT 稳定化与 full-detail/safe 变体、补丁脚本；提交 `d1e88b8`。本仓库根目录 DLL 直接来源于此。
- **Rainy7074** — 当前仓库维护者：转载、中文说明、原始快照、构建/验证脚本与工程整理。
- **Microsoft** — Windows.Gaming.Input 文档与 GameInput 头文件；其文件使用自身许可证，见 [src/thirdparty/GameInput-LICENSE.txt](src/thirdparty/GameInput-LICENSE.txt)。本仓库与 Microsoft 无关联，也未获其背书。

## 版本更新记录

| 版本 | 日期 | 内容 |
| --- | --- | --- |
| **v1.1.0** | 2026-12-25 | 工程化归档：引入真实源码/测试，新增构建、PE/溯源校验、CI、双语文档与玩家发布包。**根目录玩家 DLL 的字节与 v1.0.0 相同**。 |
| v1.0.0（初始转载） | 2026-12-25 | 提交 `5c9c017`：`xinput1_3.dll`、README、LICENSE、SHA256.txt；原始快照保存在 `releases/v1.0.0/`。 |

详细变化与验证结果见 [CHANGELOG.md](CHANGELOG.md) 和 [docs/VERIFICATION.md](docs/VERIFICATION.md)。

## 许可

本仓库继续沿用 **MIT License**；原版权声明 `Copyright (c) 2026 CTY` 和 [LICENSE](LICENSE) 全文未改。第三方来源与再分发说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。如果你再分发 DLL，请同时保留原许可证、版权声明与本仓库来源说明。
