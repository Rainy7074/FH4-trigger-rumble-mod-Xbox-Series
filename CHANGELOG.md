# 更新日志 / Changelog

本仓库的版本号独立于上游版本号；`v1.1.0` 是工程化归档版本，不是新的震动算法版本。完整证据见 [docs/VERIFICATION.md](docs/VERIFICATION.md)。

## [1.1.0] - 2026-12-25

### 摘要

把“只有 4 个文件的转载仓库”升级为可编译、可测试、可追溯来源的工程。**根目录的玩家 DLL 未改一个字节**；新的源码构建只作为 CI 产物，未经游戏内验证不替换原发布物。

### 新增

- 来自 `ribai303/FH4-WGI@d1e88b8` 的真实 C++ 实现：`src/`（代理入口、震动调度、WGI/GameInput 后端、IAT 逻辑、导出定义与第三方 GameInput 头/许可）。
- 来自同一上游的 `tests/` 与 `tools/`：原生回归测试、补丁变体复现脚本、no-IAT 补丁脚本。
- `build.bat` 与 `tools/enter-msvc.bat`：通过 `vswhere`/`VsDevCmd` 自动发现 VS 2022 x64 C++ 工具链；输出 `build\xinput1_3.dll`，自动打印 SHA-256。
- `tools/verify_pe.py`、`tools/verify_provenance.py`、`tools/requirements.txt`：PE/架构/依赖/导出/哈希与上游补丁溯源检查。
- `tools/make_release.ps1`、`tools/verify_release.ps1`：生成并验证玩家 ZIP 包、清单与文档一致性。
- `.github/workflows/build.yml`：Windows 运行器上的构建、测试、静态检查、上游变体复现和产物上传。
- `README_EN.md`、`THIRD_PARTY_NOTICES.md`、`docs/AUDIT.md`、`docs/VERIFICATION.md`、`releases/v1.1.0/RELEASE_NOTES.md`。
- `releases/v1.0.0/`：初始四文件的原样备份；`releases/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip`：包含原始 DLL 的玩家发布包。

### 修改

- 重写中文 `README.md` 为完整项目说明（来源、原理、兼容性、安装/卸载、编译、验证、FAQ、已知问题、风险、致谢、版本记录）；新增完整英文版。
- `src/proxy.h`：`Config::backend` 的源码默认值由上游提交的 `0` 改为 `2`（WGI-only），以匹配已发布 full-detail 的实际配置；同时加注释。其余默认值不变。
- `tests/proxy_tests.cpp`：增加 `enabled`、`backend == 2`、`suppressXInput` 的默认值回归断言。
- `build.bat`、`tests/run.bat`：把上游硬编码的 VS Community 路径改成可发现任意 VS 2022 安装的入口；输出保持不变到源码构建目录。
- `.gitignore` 扩充 MSVC/Python/本地验证产物；新增 `.gitattributes` 固定文本/二进制属性。
- `SHA256.txt` 在首行保留原 DLL 哈希，并追加新发布包和发布说明文件的哈希（原单行内容在 `releases/v1.0.0/SHA256.txt` 原样保存）。

### 保留

- 根目录 `xinput1_3.dll`：184,320 字节，SHA-256 `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304`，与初始提交逐字节一致。
- `LICENSE`：MIT，`Copyright (c) 2026 CTY`，全文未改；原许可证中的 GameInput 附注路径差异在 `THIRD_PARTY_NOTICES.md` 说明。
- 原始 README、SHA256.txt、LICENSE、DLL 的 4 文件备份在 `releases/v1.0.0/`。
- 根目录 DLL 与 ribai303 的 full-detail、`output/release/xinput1_3.dll` 完全相同；没有引入未验证的新二进制作为玩家版本。

### 已验证 / 未验证

- 基线验证：原 DLL 的大小、SHA-256、x64 PE、11 个导出序号（7 个具名 + 4 个 NONAME）、导入表和“v1.0.1 加 6 字节补丁”的字节级来源均已检查。
- 自动化：GitHub Actions 构建、回归测试、PE 校验、上游补丁复现与发布包校验的实际结果记录在 [docs/VERIFICATION.md](docs/VERIFICATION.md)。
- **未验证**：本次没有启动游戏、连接手柄或做实体扳机马达实测；新编译的 DLL 不是已验证的玩家替代品。

## [1.0.0] - 2026-12-25（初始转载）

- 提交 `5c9c0171c52a3594dd9cf15a21bf64272dbf8b78`：添加 `xinput1_3.dll`（来自 ribai303/FH4-WGI 的 full-detail）、README、MIT LICENSE 和 SHA256.txt。
- 当时的仓库没有源码、测试、构建、CI 或 Release；本版本只作为历史快照记录，不单独发布 GitHub Release。
