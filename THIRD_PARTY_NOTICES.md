# 第三方声明与来源 / Third-Party Notices and Provenance

> 本仓库不是这些上游作品的原创项目。原代码、原二进制及其版权声明归原作者所有；本仓库只做整理、工程化、验证和发行归档。

## 1. 原始实现：ufsemmc / FH4TriggerRestore

- 仓库：<https://github.com/ufsemmc/FH4TriggerRestore>
- 原作者版权声明（见 `LICENSE`）：`Copyright (c) 2026 CTY`
- 版本：`v1.0.1`；提交：`0bd4552388e510ee26e520d3b48a73386448690f`
- v1.0.1 发布资产 `xinput1_3.dll` 的 SHA-256：`EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423`
- 许可：MIT（仓库根目录 `LICENSE` 为原许可证文本，未改换许可证）
- 本仓库 `src/`、`tests/` 的核心实现与测试来自该项目（经下面的 ribai303 仓库转交）。

## 2. 直接来源与稳定化修改：ribai303 / FH4-WGI

- 仓库：<https://github.com/ribai303/FH4-WGI>
- 固定提交：`d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4`（源代码快照用于本仓库 `src/`、`tests/`、`tools/`）
- 该上游在 `ufsemmc/FH4TriggerRestore` 基础上加入了：
  - 不再在 `InitThread` 中调用 `RedirectIatScan()`，避免改写主程序 IAT 触发完整性检查；
  - `xinput1_3.wgi-safe.dll` 与 `xinput1_3.wgi-full-detail.dll` 两个变体及 `tools/build-diagnostic-variants.ps1` 补丁脚本；
  - `PATCH_NOTES.md`。
- 许可：与原始项目相同的 MIT 许可证（Copyright (c) 2026 CTY）。
- 本仓库根目录 `xinput1_3.dll` 与 ribai303 的 `xinput1_3.wgi-full-detail.dll`、`output/release/xinput1_3.dll` 逐字节相同：
  `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304`。

## 3. 本仓库的整理工作（Rainy7074）

本仓库由 Rainy7074 维护，工作限于：中文/英文说明、原始版本快照、构建与测试入口、PE/哈希/溯源检查、GitHub Actions 和发布包；不宣称拥有上游代码或原始 DLL 的著作权。

对上游源码的唯一功能性默认值对齐是把 `src/proxy.h` 的 `backend` 默认值从 `0` 改为 `2`，以匹配已发布 full-detail 二进制只走 WGI 的行为；没有改震动算法、调用转发或数据校验。另在 `tests/proxy_tests.cpp` 增加了该默认值的回归断言。详见 `PATCH_NOTES.md`。

## 4. Microsoft.GameInput 头文件

`src/thirdparty/GameInput_v0.h` 来自 Microsoft.GameInput 可再分发包，受其自身的 Microsoft 许可证约束；许可证原文保存在 `src/thirdparty/GameInput-LICENSE.txt`。该头文件仅用于 GameInput 后端；full-detail 配置不会初始化该后端。

根目录 `LICENSE` 末尾保留了原上游说明文字，其中写的是旧目录 `src/proxy/thirdparty/GameInput-LICENSE.txt`；在本仓库实际路径是 `src/thirdparty/GameInput-LICENSE.txt`。为避免擅改原许可证文本，原样保留 `LICENSE`，在此说明路径差异。

## 5. 许可与免责声明

本仓库继续使用 MIT 许可证。MIT 许可证的原文和版权行见 [`LICENSE`](LICENSE)。第三方组件、原作者和修改来源不因本仓库的整理工作而改变。软件按“原样”提供，不附带任何明示或暗示担保；在线使用和游戏更新的风险请见 README。
