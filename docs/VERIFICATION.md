# 构建与验证记录

**状态：PASS** — GitHub Actions run #2（`51796200106`），2026-12-25。

- 运行页面：<https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/runs/51796200106>
- 对应代码提交：`e3be9497a3f34cd370be6c663a5915f3db72f137`（`main`，push）
- 开始 / 结束：2026-12-25 22:00:03 / 22:00:56（Asia/Shanghai）
- 代码与 DLL 的验证证据来自这次运行；本文档随后单独提交，不改变源码、DLL 或发布包。
- 本次运行的源码构建制品和 JSON 报告由 Actions 上传为 `source-build-and-reports`（artifact id `17851799704`，保留至 2027-01-08）。

## 1. 运行环境

| 项目 | 值 |
| --- | --- |
| 运行器 | GitHub-hosted `windows-2022`；Windows Server 2022 `10.0.20348`；镜像版本 `20261213.394.1` |
| Visual Studio | Visual Studio 2022 Enterprise（`C:\Program Files\Microsoft Visual Studio\2022\Enterprise`） |
| C++ 工具链 | MSVC v143 / C++20；源码构建 PE 的 linker 版本为 `14.44`，发布 DLL 为 `14.42` |
| Python / 检查依赖 | Python 3.12；`pefile==2024.8.26` |
| 工作流 | [`.github/workflows/build.yml`](../.github/workflows/build.yml)，`workflow_dispatch` 与 `main` push 均可触发 |

## 2. 实际通过的步骤

下面各步骤在本次运行里的结论均为 `success`：

1. **Checkout / 工具链与 Python 依赖准备。** `vswhere` 找到 VS 2022 Enterprise；`pip install -r tools/requirements.txt` 成功。
2. **源码编译。** `build.bat` 从 `src/` 生成 `build\xinput1_3.dll`：
   - 大小：`189,952` 字节
   - SHA-256：`1B3B36734E3DD2653BD6E37C5A12EE3B7BB3F7217D6A8041B172E20A3516EC10`
   - PE linker：`14.44`；PE 时间戳：`2026-12-25T14:00:42Z`；映像大小：`0x32000`
3. **原生回归测试。** `tests\run.bat` 输出 `All regression tests passed.`，并通过以下检查：
   - only main executable imports redirected; DLL load/unload leaves no cached slots
   - disabled initialization, later third-party hooks and function entry bytes preserved
   - full-detail defaults (enabled, WGI-only backend, suppressXInput)
   - bounded PE reads, conditional IAT writes, page protections
   - native R8 forwarding through both entries; invalid data and unavailable output fall back
4. **PE 校验。** `verify_pe.py` 对根目录发布 DLL 与新的源码构建都返回 `RESULT: PASS`：
   - 两者均为 AMD64、PE32+、DLL，具备 NX / DYNAMIC_BASE；
   - 都导出 7 个具名 XInput 函数和 4 个 NONAME 序号（100–103）；
   - 根目录发布 DLL：184,320 字节，SHA-256 `804E…E304`，PE 时间戳 2026-09-05，linker 14.42；导入 23 个模块 / 97 个函数；
   - 新构建：189,952 字节，SHA-256 `1B3B…EC10`，PE 时间戳 2026-12-25，linker 14.44；导入 24 个模块 / 95 个函数；
   - 两者 Authenticode 目录均为 0（未签名）；导入模块均在检查器允许的 Windows 系统 DLL 范围内。
5. **溯源比较。** `verify_provenance.py` 核对 ufsemmc v1.0.1 资产 SHA-256 为 `EEA0…4423`，与发布的差集恰为 6 字节（`0x422`–`0x426` 的 5 个 NOP，`0x2902C` 的 backend=2）；`RESULT: PASS`。
6. **上游补丁工具复现。** 用 `tools/build-diagnostic-variants.ps1` 对 v1.0.1 资产重新生成两个变体：full-detail 的 SHA-256 等于根目录发布 DLL，safe 的 SHA-256 等于 `16F8…FC9C`。
7. **发布包。** `tools/verify_release.ps1` 返回 `PASS: release zip manifest, docs, and original full-detail DLL verified`；ZIP SHA-256 为 `926E3BC561973C501FEF97E327459E42D595A712F42FC9DCE167172C7554DA93`。
8. **产物上传。** 上传 `build/xinput1_3.dll`、PE/比较 JSON 和上游复现的三个 DLL 变体；Actions 的检查摘要由 JSON 自动生成。

## 3. 已发布二进制与原始版本完整性

| 检查 | 结果 |
| --- | --- |
| 根目录 `xinput1_3.dll` 与初始提交相比 | 0 字节改动 |
| 根目录 DLL SHA-256 | `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304` |
| 根目录 DLL 与 ribai303 full-detail 相同 | 通过（`verify_provenance.py` 与补丁复现双重核对） |
| 原始 `LICENSE` 与初始提交相比 | 0 字节改动（`Copyright (c) 2026 CTY`，MIT） |
| 初始 4 文件快照 `releases/v1.0.0/` | 存在；其中快照 DLL 与根目录发布 DLL 哈希相同 |
| 发布 ZIP 中的 DLL | 与根目录发布 DLL 哈希相同；`verify_release.ps1` 通过 |

发布包内文件清单 `SHA256SUMS.txt`、包内文档、包内 DLL 与仓库版本一致；根 `SHA256.txt` 的 5 条文件哈希在提交前已逐条用程序核对。

## 4. 新编译 DLL 为什么与旧 DLL 不一致

源码构建并不是把根目录发布 DLL 原样覆盖：它是从本仓库源码重新编译出的独立文件，**不能保证逐字节相同**，也没有被冒充成已重新做游戏内验证的玩家版本。

| 属性 | 根目录发布 DLL | 新源码构建（run #2） |
| --- | ---: | ---: |
| 大小 | 184,320 | 189,952（+5,632） |
| SHA-256 | `804E…E304` | `1B3B…EC10` |
| PE linker 版本 | 14.42 | 14.44 |
| PE 时间戳（UTC） | 2026-09-05 17:12:07 | 2026-12-25 14:00:42 |
| SizeOfImage | `0x30000` | `0x32000` |
| 导入模块 / 函数 | 23 / 97 | 24 / 95 |
| 具名 / NONAME 导出 | 7 / 4（完全一致） | 7 / 4（完全一致） |
| 共同前缀（184,320 字节）差异 | — | 163,042 个字节不同，分布在 11,831 段 |
| 总差异计数（共同前缀 + 长度差） | — | 168,674 |

**可以直接确认的原因：** 发布物是 ufsemmc v1.0.1 的二进制补丁，其编译时间、linker 14.42 和引入的代码都保留在旧二进制中；新构建使用当前 runner 的 VS 2022 / linker 14.44、全新的 PE 时间戳，并增加了一个 `.fptable` 节（`0x100` 虚拟大小 / `0x200` 原始大小），导入表也从 23 个模块 / 97 个函数变为 24 个模块 / 95 个函数（如新增 WinRT API-set 入口、少了 ReadProcessMemory / VirtualQuery / K32GetModuleInformation 等）。

这些差异说明：**不能用“SHA-256 不相同”推断功能失败，也不能反过来用编译或 PE 检查宣称功能已完全等价。** 结论应限定为：同一份源码成功编译、导出 ABI 和全部现有回归测试通过；没有证明它会在真实游戏进程中表现完全一致。因此未经验证前，玩家仍用根目录原始 DLL。

另外，run #1 与 run #2 的生产源码相同但构建哈希不同（`E60A…3E29` → `1B3B…EC10`，大小、linker 和导入数量不变）；PE 时间戳从 13:56:16Z 变为 14:00:42Z。这说明当前 `build.bat` 不是逐字节可复现构建；要比较功能时不能只看哈希。

## 5. 首次运行的失败与修正（保留记录）

- 首次运行：[`51795703994`](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/runs/51795703994)（提交 `f8c1765`），`conclusion: failure`。
- 构建、五组回归测试、PE 校验、溯源比较和上游补丁复现当时均已成功；失败发生在 `Verify committed player package`：`Packaged LICENSE is stale; rebuild the archive`。
- 原因：`LICENSE` 在 Windows 检出时从 LF 转成 CRLF，而 ZIP 由本地 LF 文件生成；同时包内 `SHA256SUMS.txt` 由 Windows PowerShell `Set-Content` 写成 CRLF，和 Git 归一化后的 LF 版本不一致。
- 修正：在 `.gitattributes` 中固定 `LICENSE text eol=lf`；`make_release.ps1` 显式以 LF 写清单；重新生成 ZIP 并更新哈希。
- 该次失败还暴露出 `verify_provenance.py` 在文件长度不同时把差异数显示为 0 的问题；现在分别报告共同前缀差异、尺寸差和总差异。run #2 的 JSON 证实修复生效。

## 6. 本次没有验证的内容

- 没有启动《极限竞速：地平线4》，没有连接实体 Xbox 手柄，也没有用扳机马达验收；CI 的 WGI/震动后端是测试桩。
- 没有验证其他游戏版本、其他手柄、有线/蓝牙重连、多手柄映射、休眠恢复、Steam 之外的分发版本。
- 没有给新的源码构建做长期运行、崩溃率或反作弊/在线环境测试。
- 没有把源码构建放进 `releases/v1.1.0` 玩家包，也没有用它替换根目录 DLL。

## 7. 可复核入口

- Actions 运行（含完整日志）：<https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/runs/51796200106>
- 审查依据：[AUDIT.md](AUDIT.md)
- 补丁和源码对齐：[PATCH_NOTES.md](../PATCH_NOTES.md)
- 发布包：[`releases/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip`](../releases/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip)
- 根目录校验：[`SHA256.txt`](../SHA256.txt)
