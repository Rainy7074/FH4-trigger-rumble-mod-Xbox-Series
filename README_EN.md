# FH4 Trigger Rumble Mod (Xbox Series / Xbox One · Steam)

[简体中文](README.md) | English

[![Build and verify](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Release: v1.1.0](https://img.shields.io/badge/release-v1.1.0-brightgreen)](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/tag/v1.1.0)

> **Provenance notice: this is not an original mod.** The implementation comes from [ufsemmc/FH4TriggerRestore](https://github.com/ufsemmc/FH4TriggerRestore) (copyright line: `Copyright (c) 2026 CTY`). The full-detail variant comes from [ribai303/FH4-WGI](https://github.com/ribai303/FH4-WGI). This repository only curates, verifies, documents, and packages the work. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the full provenance.

An `xinput1_3.dll` proxy mod that restores independent left/right **impulse-trigger rumble** for **Xbox One / Xbox Series controllers** in the **Steam version of Forza Horizon 4**. The game computes four vibration channels, but the Steam version submits them through XInput 1.3, which only carries the two grip motors.

**Players:** download the [v1.1.0 release package](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/download/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip) or use `xinput1_3.dll` at the repository root. The player DLL in v1.1.0 is byte-for-byte identical to the initially reposted full-detail DLL. This release adds source, build, tests, and documentation; it does not change the rumble implementation.

## Contents

- [Status](#status)
- [Features](#features)
- [How it works](#how-it-works)
- [Controllers and game versions](#controllers-and-game-versions)
- [Install and uninstall](#install-and-uninstall)
- [Verify and build](#verify-and-build)
- [Project layout](#project-layout)
- [Tests and verification](#tests-and-verification)
- [FAQ](#faq)
- [Known issues and limitations](#known-issues-and-limitations)
- [Risk notice](#risk-notice)
- [Upstream projects and credits](#upstream-projects-and-credits)
- [Version history](#version-history)
- [License](#license)

## Status

| Item | Value |
| --- | --- |
| Target | Steam Forza Horizon 4, AppID `1293830` |
| Recommended variant | **full-detail**: Windows.Gaming.Input only; returns without calling the real `XInputSetState` while WGI is healthy |
| Player DLL | [xinput1_3.dll](xinput1_3.dll), 184,320 bytes |
| DLL SHA-256 | `804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304` |
| Matching upstream | `ribai303/FH4-WGI@d1e88b8d581b9ae24d262ec2b5a54fa65bc35ff4` |
| Project version | `v1.1.0` (player binary unchanged; see [CHANGELOG.md](CHANGELOG.md)) |
| License | MIT, original copyright `Copyright (c) 2026 CTY` (see [LICENSE](LICENSE)) |

## Features

- Proxies the game’s XInput 1.3 calls through a game-local `xinput1_3.dll` while keeping the original XInput exports and forwarding.
- Reads the left and right trigger intensities already computed by the game and sends them through Windows.Gaming.Input (WGI) as `LeftTrigger` / `RightTrigger`.
- Sends the original grip-motor values through WGI as well, keeping all four channels on one output path.
- In full-detail, the proxy skips the real XInput call only when WGI is healthy and the current call passed the native-wrapper signature and value checks. Invalid data, an unmatched caller, or unavailable WGI falls back to the system XInput.
- Does not modify controller firmware, pairing, button mappings, calibration, or the system copy of `xinput1_3.dll`. There is no installer or registry change.

## How it works

```text
ForzaHorizon4.exe (Steam)
  └─ XInput 1.3 import → game folder\xinput1_3.dll (this proxy)
       ├─ reads the ordinary grip-motor fields from the XInput call
       ├─ validates a 33-byte native-wrapper signature and reads 12-byte NativeHaptics (2 grips + 2 triggers)
       ├─ HapticsSubmit → worker thread (120 Hz default) → Windows.Gaming.Input
       └─ fallback / WGI unavailable → original XInput from System32\xinput1_3.dll
```

1. **Proxy loading.** Windows finds the proxy in the game folder first. It loads the real DLL by full path from `%SystemRoot%\System32\xinput1_3.dll` and forwards named and ordinal exports such as `GetState`, `SetState`, and `GetCapabilities`.
2. **Recovering the discarded channels.** The game builds a 12-byte native block: two `uint16` grip-motor values and two `float` trigger values in 0–1. The Steam XInput 1.3 call only carries the first two. The proxy checks the 33-byte wrapper signature at the return address, checks the two grip fields against the real `XINPUT_VIBRATION`, and requires both trigger floats to be in `[0,1]` before submitting the block. Otherwise it does not take over that call.
3. **Four-channel output.** The worker packs grips and triggers (default scales are 1) into `GamepadVibration`: `LeftMotor`, `RightMotor`, `LeftTrigger`, `RightTrigger`, then calls WGI `Gamepad.Vibration()`. With one WGI gamepad it uses index 0; otherwise it uses the XInput slot index (`forcePadIndex` defaults to -1).
4. **The full-detail choice.** `Config::backend = 2` enables WGI only and does not initialize GameInput. `Config::suppressXInput = true`. While WGI is healthy, `XInputSetState` does not call system XInput, preventing its two-channel motor state from overwriting WGI’s four-channel state. The safe variant would continue calling XInput; this repository does not ship it.
5. **No IAT rewrite.** The source is the ribai303 no-IAT variant: `InitThread` does not call `RedirectIatScan()`, avoiding runtime integrity checks in the game executable around PR-stunt transitions. `iatredirect.cpp` and the `Direct_*` functions remain compiled and covered by regression tests, but startup does not rewrite the game IAT.
6. **Compatibility fallbacks.** The upstream signature allow-list and safe data checks remain. If the signature differs, a pointer is unreadable, a float is NaN/out of range, WGI has no gamepad, or the DLL is being unloaded, the code falls back. A game update may therefore lose trigger rumble, but an arbitrary `XInputSetState` call will not be treated as a four-channel block.

Export ABI ([src/xinput1_3.def](src/xinput1_3.def)): named ordinals `@2`–`@8` and NONAME ordinals `@100`–`@103`.

## Controllers and game versions

| Item | Status |
| --- | --- |
| Game | Steam Forza Horizon 4 (AppID `1293830`) |
| Game build with a test record | `1.478.564.0`, Windows 11 x64 |
| Controller with a test record | Xbox Series wireless controller over Bluetooth, Windows 11; from the old README/local installation notes |
| Upstream-supported controllers | Xbox One / Xbox Series; other Xbox models and other controllers are unverified |
| Microsoft Store / Xbox version | Upstream says these versions do not need the mod; not tested here |
| Other games, game versions, Windows versions, controllers | **Not verified**; do not assume compatibility |

The “test record” above is a pre-existing repository record, not a new hardware test performed for this CI run. Trigger rumble requires controller hardware with independent trigger motors; controllers without those motors can only get ordinary grip vibration.

## Install and uninstall

### Install (full-detail)

1. **Exit the game completely.**
2. Find the game folder in the Steam library, next to `ForzaHorizon4.exe`, for example `...\steamapps\common\ForzaHorizon4\`. The Steam library may be on any drive.
3. If the folder already has an `xinput1_3.dll`, move it outside the game folder as a backup first. Do not overwrite an unknown file.
4. Copy the repository-root [xinput1_3.dll](xinput1_3.dll) (or the DLL inside the [v1.1.0 package](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/releases/download/v1.1.0/FH4-Trigger-Rumble-v1.1.0.zip)) into that folder, next to `ForzaHorizon4.exe`.
5. Start the game. No installer, administrator rights, registry change, or controller-setting change is required.

Keep only one file named `xinput1_3.dll` there. Do not mix safe, full-detail, or unrelated downloads. Check the SHA-256 using [Verify and build](#verify-and-build) before installing.

### Uninstall / roll back

1. Exit the game.
2. Delete `xinput1_3.dll` from the game folder. Restore your backup if you had one.
3. Optionally use Steam’s “Verify integrity of game files”. The mod writes no registry keys, changes no system DLL, and flashes no controller firmware, so there is nothing else to undo.

## Verify and build

### Check the existing DLL

Expected SHA-256:

```text
804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304  xinput1_3.dll
```

PowerShell:

```powershell
(Get-FileHash -Algorithm SHA256 -LiteralPath '.\xinput1_3.dll').Hash
```

`SHA256.txt` records the root DLL, release package, and release-related files. `releases/v1.1.0/SHA256SUMS.txt` is the checksum list inside the player package. The original single-line checksum is preserved at [releases/v1.0.0/SHA256.txt](releases/v1.0.0/SHA256.txt).

### Build requirements

- Windows 10/11 x64.
- **Visual Studio 2022** with the “Desktop development with C++” workload, including MSVC v143, C++/WinRT headers, and a Windows 10/11 SDK.
- The build uses C++20, `Windows.Foundation`, `Windows.Gaming.Input`, and `WindowsApp.lib`. No separate GameInput SDK is needed.

From a normal Command Prompt or PowerShell at the repository root:

```bat
build.bat
tests\run.bat
```

`build.bat` finds the x64 toolchain through `vswhere`/`VsDevCmd`, writes `build\xinput1_3.dll`, and prints its SHA-256. It **never overwrites the player DLL at the repository root** and does not package automatically. `tests\run.bat` writes test intermediates to `obj\tests\`. Both output directories are ignored by `.gitignore`.

Optional static checks (Python 3.10+):

```powershell
python -m pip install -r tools\requirements.txt
python tools\verify_pe.py xinput1_3.dll --expected-sha256 804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304 --expected-size 184320
python tools\verify_pe.py build\xinput1_3.dll
```

`tools\verify_pe.py` checks PE32+/x64, DLL flags, NX/DYNAMIC_BASE, export names and ordinals, that imports are expected Windows system modules, and the Authenticode directory state. A fresh source build may have a different SHA-256 from the published DLL, but **it must not be treated as a verified player replacement** without in-game validation.

### Provenance and comparison

`tools\verify_provenance.py` checks the six-byte difference between the upstream v1.0.1 asset and the published DLL, and compares a fresh source build:

```powershell
# Download the ufsemmc/FH4TriggerRestore v1.0.1 xinput1_3.dll asset as upstream-v1.0.1.dll first.
python tools\verify_provenance.py --published xinput1_3.dll --upstream-v101 upstream-v1.0.1.dll --source-build build\xinput1_3.dll
```

After downloading the v1.0.1 asset, `tools\build-diagnostic-variants.ps1` can also reproduce the full-detail file. See [PATCH_NOTES.md](PATCH_NOTES.md) for offsets, meaning, and the `backend=2` source alignment.

### GitHub Actions

[`.github/workflows/build.yml`](.github/workflows/build.yml) builds on a `windows-2022` runner with Visual Studio 2022, runs the regression tests, executes the PE and provenance checks, and uploads the source build and JSON reports. See [docs/VERIFICATION.md](docs/VERIFICATION.md) for the latest actual result and compiler version; the [Actions page](https://github.com/Rainy7074/FH4-trigger-rumble-mod-Xbox-Series/actions/workflows/build.yml) is authoritative for current status.

## Project layout

```text
.
├─ .github/workflows/build.yml   Windows build, tests, validation, artifact upload
├─ src/                           real C++ implementation and xinput1_3.def
├─ tests/                         native regression tests (hardware-free stubs)
├─ tools/                         PE/hash/provenance tools and upstream patch tools
├─ docs/AUDIT.md                  audit evidence and upstream comparison
├─ docs/VERIFICATION.md           actual build and verification result
├─ releases/v1.0.0/               original four-file snapshot (byte-for-byte backup)
├─ releases/v1.1.0/               player ZIP, release notes, checksum list
├─ build.bat                      one-command build into build\xinput1_3.dll
├─ xinput1_3.dll                  original, usable full-detail DLL (bytes unchanged)
└─ README.md / README_EN.md       Chinese/English documentation
```

The upstream implementation keeps its only header `proxy.h` beside the `.cpp` files in `src/`. There is no public SDK header, so no empty `include/` directory was invented.

## Tests and verification

- **Native regression tests.** `tests/proxy_tests.cpp` and `tests/test_runner.cpp` build a test proxy from the production sources and exercise data validation, safe pointer-read failure, fallback when WGI is unavailable, IAT behavior after DLL load/unload, and protection of third-party hooks. They stub WGI and never send vibration to physical hardware.
- **PE static checks.** `tools/verify_pe.py` checks x64, export ordinals, and imports.
- **Provenance check.** It verifies that the published root DLL equals upstream v1.0.1 plus the six-byte full-detail patch.
- **Fresh-build comparison.** CI records both hashes separately, counts differing bytes, and never replaces the release DLL with the fresh build.
- **Not done.** This run did not start the game, connect a controller, or validate physical trigger motors. WGI output and the haptics thread are stubbed in tests. Version and hardware compatibility still rely on the pre-existing record and future user reports.

Full evidence: [docs/VERIFICATION.md](docs/VERIFICATION.md) and [docs/AUDIT.md](docs/AUDIT.md).

## FAQ

**No trigger rumble after copying?** Confirm the DLL is directly beside `ForzaHorizon4.exe`, the file extension is not accidentally `.dll.dll`, and the hash matches. Then check the game build, whether the controller has trigger motors, and whether another mod owns that DLL name. Remove this DLL to confirm ordinary rumble still works.

**Does it affect buttons, sticks, or grip vibration?** There is no button remapping. In full-detail the grip values are sent through WGI together with the triggers; unmatched signatures or unavailable WGI should fall back to system XInput. Without hardware testing, no claim is made for every game state.

**What is the difference between safe and full-detail?** While WGI is healthy, full-detail does not call system `XInputSetState` at all and gives all four channels to WGI. Safe still calls system XInput, which may immediately overwrite WGI state. This repository ships only full-detail.

**Does it work with the Microsoft Store/Xbox version?** That version does not need it. This repository targets Steam; the upstream says Microsoft Store/Xbox versions already support trigger rumble. This repository did not retest them.

**Will it survive a game update?** Unverified. The proxy relies on the game’s native wrapper instruction signature and 12-byte layout. The signature check falls back to system XInput when it no longer matches. If it stops working or crashes after an update, exit the game and remove the DLL.

**Why does a rebuild have a different hash?** The published DLL is a binary patch of upstream v1.0.1; a rebuild uses a new toolchain/timestamp. Matching logic is not the same as matching bytes. Until there is an in-game test, use the published DLL at the repository root.

**Is the DLL safe? Why might antivirus flag it?** It is an unsigned native DLL that proxies in-process XInput calls. Defenders may flag unsigned or injected code. Do not disable protection for it. Check the SHA-256, review the source, or compile locally; static checks are not a proof of safety.

**Does it change my system, registry, or controller firmware?** No. It loads into the game process, loads system XInput by absolute path, and does not touch the system directory, registry, or controller firmware.

**What about multiple controllers?** One WGI gamepad maps to index 0; otherwise the XInput slot index is used. This mapping is untested with multiple controllers. `forcePadIndex` is a source-level setting with no UI.

## Known issues and limitations

- This engineering upgrade did not rerun an in-game test; the recorded game build and Xbox Series Bluetooth environment come from the old README/local installation record.
- A rebuilt DLL is not guaranteed to match the original release bytes. The player package contains the archived original DLL.
- Windows x64 only; x86 and ARM64 are not built.
- Full-detail uses WGI. GameInput code is present but disabled. If WGI is unavailable, the fallback loses trigger output.
- The wrapper signature and 12-byte native layout are reverse-engineered game internals from upstream. Other game versions or games are not guaranteed to match.
- The original worker shutdown path detaches a thread that may still be running when the process exits. Forced in-process `FreeLibrary` could theoretically race with it. This was left unchanged to avoid altering the original behavior.
- No logs, diagnostics panel, or in-game configuration UI; `Config` is a compile-time default.
- Single/multiple-controller WGI mapping, Bluetooth vs. wired, sleep, and reconnect were not revalidated here.

## Risk notice

- **Unsigned third-party DLL.** Use only a Release from this repository or a copy you built and hash-checked yourself.
- **Use online at your own risk.** It changes the in-process XInput call path and could trigger anti-cheat/integrity checks or account consequences. The upstream explicitly warns about online use.
- **Back up first, keep a rollback.** Save any pre-existing DLL. If a crash, input problem, or other issue occurs, exit the game and delete only the game-folder `xinput1_3.dll`.
- **Do not modify the original release.** The root `xinput1_3.dll` is the usable version from before this upgrade and must stay at SHA-256 `804E…E304`. A new, unverified compile is not a release replacement.
- **No security or compatibility guarantee.** Static checks, hashes, and regression tests cannot prove every machine or game build is safe and crash-free.

## Upstream projects and credits

- **[ufsemmc/FH4TriggerRestore](https://github.com/ufsemmc/FH4TriggerRestore)** — original implementation and real C++ source; v1.0.1 (`0bd4552`), license copyright `Copyright (c) 2026 CTY`.
- **[ribai303/FH4-WGI](https://github.com/ribai303/FH4-WGI)** — no-IAT stabilization, full-detail/safe variants, and patch scripts; commit `d1e88b8`. The root DLL comes directly from this repository.
- **Rainy7074** — current repository maintainer: repost, Chinese documentation, original snapshot, build/validation scripts, and engineering curation.
- **Microsoft** — Windows.Gaming.Input docs and the GameInput header; its files use their own license at [src/thirdparty/GameInput-LICENSE.txt](src/thirdparty/GameInput-LICENSE.txt). This repository is not affiliated with or endorsed by Microsoft.

## Version history

| Version | Date | Change |
| --- | --- | --- |
| **v1.1.0** | 2026-12-25 | Engineering archive: real source/tests, build, PE/provenance checks, CI, bilingual docs, and player package. **The root player DLL is byte-for-byte unchanged from v1.0.0.** |
| v1.0.0 (initial repost) | 2026-12-25 | Commit `5c9c017`: `xinput1_3.dll`, README, LICENSE, SHA256.txt; the original snapshot is kept in `releases/v1.0.0/`. |

See [CHANGELOG.md](CHANGELOG.md) and [docs/VERIFICATION.md](docs/VERIFICATION.md) for details.

## License

The repository continues to use the **MIT License**; `Copyright (c) 2026 CTY` and the full [LICENSE](LICENSE) text are unchanged. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party provenance and redistribution notes. When redistributing the DLL, keep the original license, copyright notice, and this repository’s provenance notice.
