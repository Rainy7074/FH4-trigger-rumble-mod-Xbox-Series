# 补丁说明 / Patch Notes

本文记录本仓库 **full-detail 版本** 的二进制补丁、源码对齐和工程化改动。原始许可证与版权声明没有修改。

## 1. 已发布 full-detail DLL 的来源

根目录 `xinput1_3.dll` 是上游 `ufsemmc/FH4TriggerRestore` v1.0.1 发布资产经过 ribai303 的补丁脚本得到的 full-detail 变体；它来自二进制补丁，不是本次由新源码重新编译出的文件。

| 项目 | SHA-256 |
| --- | --- |
| ufsemmc/FH4TriggerRestore v1.0.1 | `EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423` |
| 本仓库 `xinput1_3.dll` / ribai303 full-detail | `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304` |
| ribai303 safe（本仓库不随玩家包发布） | `16F834EA2EF7221490A22A4C456BCFFFDD8C46E286FAF21F54CF60F36EA1FC9C` |

### v1.0.1 → full-detail 的 6 个字节

`tools/build-diagnostic-variants.ps1` 先核对 v1.0.1 的 SHA-256，再核对固定指令/配置字节，随后只修改以下位置：

| 文件偏移 | v1.0.1 | full-detail | 作用 |
| --- | --- | --- | --- |
| `0x422`–`0x426` | `E8 A9 4E 00 00` | `90 90 90 90 90` | 把 `InitThread` 中调用 `RedirectIatScan()` 的 5 字节 call 替换为 NOP，不再改写主程序 IAT。 |
| `0x2902C` | `00 00 00 00` | `02 00 00 00` | `Config::backend = 2`，仅使用 Windows.Gaming.Input 后端。 |

`0x29024`（`Config::suppressXInput`）在 v1.0.1 中已经是 `01`，full-detail 保留为 `01`：WGI 健康时跳过原来的 `XInputSetState`，避免两套输出争抢同一个四通道状态。safe 变体除了上述 6 字节外，还把这个字节从 `01` 改为 `00`，因此不是本仓库的推荐版本。

本地与 CI 用 `tools/verify_provenance.py` 复核这 6 个差异位置和字节值；`tools/build-diagnostic-variants.ps1` 则能从 v1.0.1 发布资产复现同一个 full-detail 文件。

## 2. 源码与已发布 full-detail 的对应关系

直接来源 `ribai303/FH4-WGI@d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4` 的 `src/dllmain.cpp` 已经没有 `RedirectIatScan()` 调用，与二进制里的“跳过 IAT”改动一致；但该提交中 `Config::backend` 的源码默认值仍是 `0`（先尝试 GameInput，再回退 WGI），不等于已发布 full-detail 的 `backend=2`。

因此本仓库只为 full-detail 做了以下**最小对齐**：

- `src/proxy.h`：`Config::backend` 默认值 `0` → `2`，并加说明注释；不改变其他默认值、算法或接口。
- `tests/proxy_tests.cpp`：在原有回归测试前断言 `enabled == true`、`backend == 2`、`suppressXInput == true`。
- 其他生产源文件保持来自固定提交的原样（只有 `proxy.h` 的这一处默认值对齐）。**没有**手写或猜测任何游戏内存地址；本仓库不包含新的内存 hook。

`out_gameinput.cpp` 仍会编译进 DLL，但 full-detail 的 `backend=2` 不会初始化 GameInput；这是保留上游源码完整性的做法。`iatredirect.cpp` 与 `RedirectIatScan()` 仍被编译并由回归测试覆盖，但启动路径不调用它。

## 3. 关于“重新编译的 DLL 是否与原始相同”

不能预先承诺逐字节相同。原始文件是 v1.0.1 的二进制补丁结果，而重新编译会受 MSVC 版本、Windows SDK、链接器时间戳/调试信息等影响。CI 会把新编译的 `build\xinput1_3.dll` 与已发布 `xinput1_3.dll` 分开计算 SHA-256，并用 `tools/verify_provenance.py` 报告差异字节数和范围；结果见 [`docs/VERIFICATION.md`](docs/VERIFICATION.md)。

在游戏内重新验证之前，玩家应继续使用根目录的原始 full-detail DLL（及 `releases/v1.1.0` 中逐字节相同的副本），不要把 CI 的源码构建产物直接当成已验证的替代品。

## 4. 工程化新增（不改变发行 DLL）

- `build.bat` 与 `tools/enter-msvc.bat`：通过 `vswhere`/`VsDevCmd` 定位 VS 2022 x64 工具链，输出到 `build\xinput1_3.dll`，自动打印 SHA-256，绝不覆盖根目录发布物。
- `tests/run.bat`：沿用上游的本地回归测试（原生调用数据校验、回退、IAT 保护、DLL 卸载等），新增 full-detail 默认值断言。
- `tools/verify_pe.py`：检查 x64/PE32+、DLL 标志、导出函数与序号、导入依赖白名单、无数字签名状态等。
- `tools/verify_provenance.py`：核对发布物哈希及 v1.0.1 → full-detail 的精确补丁位置，并比较新编译产物。
- `.github/workflows/build.yml`：在 GitHub 托管的 Windows 运行器上构建、测试、运行 PE/溯源检查并上传产物。
