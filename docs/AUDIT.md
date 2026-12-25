# 项目审查与升级依据

审查日期：2026-12-25（Asia/Shanghai）。审查对象是当时的 `main` 提交 `5c9c0171c52a3594dd9cf15a21bf64272dbf8b78`。本记录只描述可复核的事实，并区分上游记录、本次验证和尚未验证的内容。

## 1. 审查时仓库状态

通过已登录的 Edge 浏览器打开了 <https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series>，并逐个查看了 README、LICENSE、SHA256.txt 和 DLL 文件页面；随后克隆同一提交到本地做字节级核验。

当时的仓库只有 4 个文件、1 条提交、没有 Release：

| 文件 | 字节 | SHA-256（DLL）或说明 |
| --- | ---: | --- |
| `xinput1_3.dll` | 184,320 | `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304` |
| `README.md` | 3,620 | 中文转载说明；准确署名上游和 MIT 许可 |
| `LICENSE` | 1,244 | MIT，`Copyright (c) 2026 CTY`；末尾含 Microsoft.GameInput 说明 |
| `SHA256.txt` | 80 | 只有一行：上述 DLL 小写哈希 + 文件名 |

结论：README 的“整理与转载、不是原创作者”、DLL 大小、DLL 哈希和 SHA256.txt 互相一致；README、License 的版权归属没有错标。仓库不是“空壳骗人”，但确实只有**发布物**，不是完整工程。

## 2. 原始 DLL 的静态检查

- 文件大小：184,320 字节；SHA-256 与 SHA256.txt 一致。
- PE：x64（AMD64）、PE32+、DLL 标志存在；链接器 14.42；PE 时间戳 2026-09-05 17:12:07 UTC。
- 签名：Authenticode 目录大小为 0，未签名。
- 导出：7 个具名 XInput 导出（含 `XInputSetState @3`、`XInputGetState @2`、`XInputGetCapabilities @4` 等），另有 4 个 NONAME 序号导出（`@100`–`@103`）。
- 导入：23 个模块、97 个函数；均为 Windows API-set、KERNEL32.dll 或 OLEAUT32.dll。未出现 WinHTTP/WinINet/WS2_32 等联网模块（这不是“绝对安全”的证明）。
- 该 DLL 与 `ufsemmc/FH4TriggerRestore` v1.0.1 发布资产同为 x64、相同导入/导出表签名，大小相同。

在审查开始前，本地安装记录显示游戏目录中的 `xinput1_3.dll` 也曾是这个哈希；安装记录本身写明“没有启动游戏做扳机震动实测”。因此本次没有把旧 README 中的使用反馈重新包装成我们的新验证。

## 3. 两个上游项目

### 3.1 `ufsemmc/FH4TriggerRestore`（原始实现）

- 仓库：<https://github.com/ufsemmc/FH4TriggerRestore>
- 最新/发布提交：`0bd4552388e510ee26e520d3b48a73386448690f`（2026-09-05，`Fix IAT redirection and hook compatibility`）
- 发布：`v1.0.1`；资产 `xinput1_3.dll` 的 SHA-256 = `EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423`。
- 许可证：MIT，`Copyright (c) 2026 CTY`。
- 目录：`src/`（5 个 cpp、`proxy.h`、`.def`、第三方 GameInput 头/许可）、`tests/`（4 个测试源码/定义）、`build.bat`、README、PATCH/测试脚本。
- 说明：使用代理 `xinput1_3.dll`，读取游戏原生震动块中被 XInput 丢弃的左右扳机值，再经 GameInput/WGI 发送；上游 README 明确提醒会改 IAT、在线自担风险。

### 3.2 `ribai303/FH4-WGI`（当前仓库的直接来源）

- 仓库：<https://github.com/ribai303/FH4-WGI>
- 固定提交：`d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4`（2026-10-10，`Add files via upload`）。
- 许可：同为 MIT、`Copyright (c) 2026 CTY`。
- 相对原始项目的关键变化（逐文件比较 0bd4552 源码树）：
  - `src/dllmain.cpp` 的 `InitThread` 不再调用 `RedirectIatScan()`，改为“加载同目录 `xinput1_3.dll` 已经能代理导入，重写主程序 IAT 可能在 PR stunt 状态切换时触发完整性检查”的注释；
  - 新增 `PATCH_NOTES.md`、`tools/patch-no-iat.ps1`、`tools/build-diagnostic-variants.ps1`；
  - 提交二进制 `xinput1_3.wgi-safe.dll`、`xinput1_3.wgi-full-detail.dll` 与 `output/release/xinput1_3.dll`；
  - 其余 `src/`、`tests/` 与原始网站在该提交上相同。

## 4. 本仓库 DLL 的精确来源（字节级）

当前 `xinput1_3.dll` 与 ribai303 的 `xinput1_3.wgi-full-detail.dll`、`output/release/xinput1_3.dll` **逐字节相同**。相对 ufsemmc v1.0.1 只有 6 个字节不同：

| 偏移 | v1.0.1 → full-detail | 含义 |
| --- | --- | --- |
| `0x422`–`0x426` | `E8 A9 4E 00 00` → `90…90` | 跳过 `InitThread` 里的 `RedirectIatScan()` 调用 |
| `0x2902C` | `00 00 00 00` → `02 00 00 00` | `Config::backend` 改为 2：只用 WGI |

`Config::suppressXInput` 对应的 `0x29024` 在 v1.0.1 已经是 `01`；full-detail 保留为 1。safe 版本相对 full-detail 只多改了这个字节（1→0），因此 safe 会继续调用原 XInput，可能覆盖 WGI 输出；本仓库不发布 safe。

## 5. 发现的缺口

1. **没有源码、构建、测试、打包或 CI**：无法从仓库复现任何东西，也无法做可重复检查。
2. **许可证的第三方附注没有对应文件**：`LICENSE` 提到 `src/proxy/thirdparty/GameInput-LICENSE.txt`，审查时仓库没有 `src/`，实际上游路径是 `src/thirdparty/GameInput-LICENSE.txt`。
3. **说明不够工程化**：缺双语、编译/校验步骤、目录结构、已知问题、详尽风险与可追溯版本记录；虽然旧 README 的事实基本正确。
4. **源码默认配置与 full-detail 发布物不完全对应**：ribai303 的源码虽已删除 IAT 调用，但 `backend` 默认仍为 0（先 GameInput、再 WGI）；直接编译不等于已发布 full-detail 的 WGI-only 路径。
5. **没有历史发布包/Release**：玩家只能取根目录裸 DLL；无法同时获得原版归档和可校验的发布资产。

## 6. 本次处理与成功标准

1. 保持根目录 `xinput1_3.dll` 及 `LICENSE` 内容不变，并在 `releases/v1.0.0/` 保留初始 4 文件快照。
2. 从 ribai303 固定提交复制真实的 `src/`、`tests/`、`tools/`；只做 `backend=2` 的默认值对齐和对应测试，不反编译、不编造、不动算法。
3. 增加 `build.bat`、回归测试入口、PE 与溯源校验工具；在 GitHub Actions Windows 运行器上编译并运行，分开比较新构建与已发布 DLL。
4. 增加中文/英文 README、CHANGELOG、PATCH_NOTES、THIRD_PARTY_NOTICES、审查与验证记录和 `v1.1.0` 玩家包（内含原始 full-detail DLL）。
5. 提交并推送，最后用 Edge 检查 GitHub 页面、Actions 和 Release；没有游戏内硬件验证就不写“通过游戏内验证”。

## 7. 未验证与剩余风险

- 本次不会在游戏里重新做扳机震动实测；CI 的回归测试用输出桩替换 WGI，并不驱动真实手柄。
- 重新编译的 DLL 与原始二进制不保证逐字节相同；在游戏内验证前不能把它当作已验证替代品。
- 游戏更新、其他游戏版本、其他手柄、其他 Windows 版本未验证；full-detail 依赖游戏原生包装器的指令签名和数据布局，签名不匹配时会安全回退到 XInput。
- DLL 无数字签名、会注入游戏进程并改变 XInput 路径；在线使用有账号/完整性风险，用户应自行评估并保留原文件。
- 上游源码的卸载路径使用 detach 的 worker 线程，若在进程退出之外强制卸载 DLL 存在竞态；本次为保留兼容行为没有改动它，详见 README 已知问题。
