#!/usr/bin/env python3
"""Read-only PE, architecture, dependency, and XInput export checks."""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import pathlib
import re
import sys

try:
    import pefile
except ImportError as exc:
    raise SystemExit("Missing dependency: pip install -r tools/requirements.txt") from exc

EXPECTED_NAMED_EXPORTS = {
    "XInputEnable": 5,
    "XInputGetBatteryInformation": 7,
    "XInputGetCapabilities": 4,
    "XInputGetDSoundAudioDeviceGuids": 6,
    "XInputGetKeystroke": 8,
    "XInputGetState": 2,
    "XInputSetState": 3,
}
EXPECTED_UNNAMED_EXPORTS = {100, 101, 102, 103}
ALLOWED_IMPORT = re.compile(
    r"^(?:api-ms-win-[a-z0-9.-]+|ext-ms-win-[a-z0-9.-]+|kernel32|kernelbase|oleaut32|ntdll|ucrtbase)\.dll$",
    re.IGNORECASE,
)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dll", type=pathlib.Path)
    parser.add_argument("--expected-sha256")
    parser.add_argument("--expected-size", type=int)
    parser.add_argument("--json-out", type=pathlib.Path)
    args = parser.parse_args()

    errors: list[str] = []

    def check(condition: bool, message: str) -> None:
        if not condition:
            errors.append(message)

    if not args.dll.is_file():
        print(f"ERROR: not a file: {args.dll}", file=sys.stderr)
        return 1
    data = args.dll.read_bytes()
    digest = sha256(data)
    if args.expected_sha256:
        check(digest == args.expected_sha256.upper(), "SHA-256 does not match --expected-sha256")
    if args.expected_size is not None:
        check(len(data) == args.expected_size, "file size does not match --expected-size")

    try:
        pe = pefile.PE(data=data, fast_load=False)
    except pefile.PEFormatError as exc:
        print(f"ERROR: not a valid PE file: {exc}", file=sys.stderr)
        return 1

    machine = pe.FILE_HEADER.Machine
    magic = pe.OPTIONAL_HEADER.Magic
    dll_chars = pe.OPTIONAL_HEADER.DllCharacteristics
    check(machine == pefile.MACHINE_TYPE["IMAGE_FILE_MACHINE_AMD64"], "machine is not AMD64 (x64)")
    check(magic == pefile.OPTIONAL_HEADER_MAGIC_PE_PLUS, "optional header is not PE32+")
    check(bool(pe.FILE_HEADER.Characteristics & pefile.IMAGE_CHARACTERISTICS["IMAGE_FILE_DLL"]), "IMAGE_FILE_DLL is not set")
    check(bool(pe.FILE_HEADER.Characteristics & pefile.IMAGE_CHARACTERISTICS["IMAGE_FILE_EXECUTABLE_IMAGE"]), "IMAGE_FILE_EXECUTABLE_IMAGE is not set")
    check(bool(dll_chars & pefile.DLL_CHARACTERISTICS["IMAGE_DLLCHARACTERISTICS_NX_COMPAT"]), "NX_COMPAT is not set")
    check(bool(dll_chars & pefile.DLL_CHARACTERISTICS["IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE"]), "DYNAMIC_BASE is not set")

    exp_dir = getattr(pe, "DIRECTORY_ENTRY_EXPORT", None)
    named: dict[str, int] = {}
    unnamed: set[int] = set()
    export_problem: list[str] = []
    if exp_dir is not None:
        for symbol in exp_dir.symbols:
            if symbol.name:
                named[symbol.name.decode("ascii", "replace")] = symbol.ordinal
            else:
                unnamed.add(symbol.ordinal)
            if symbol.forwarder is not None:
                export_problem.append(f"forwarded export: {symbol.ordinal}")
            if not symbol.address:
                export_problem.append(f"zero RVA export: {symbol.ordinal}")
    check(named == EXPECTED_NAMED_EXPORTS, f"named exports differ: {named}")
    check(unnamed == EXPECTED_UNNAMED_EXPORTS, f"unnamed export ordinals differ: {sorted(unnamed)}")
    check(not export_problem, "; ".join(export_problem) or "export table problem")

    imports: dict[str, list[str]] = {}
    if hasattr(pe, "DIRECTORY_ENTRY_IMPORT"):
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            dll = entry.dll.decode("ascii", "replace")
            names = []
            for item in entry.imports:
                names.append(item.name.decode("ascii", "replace") if item.name else f"ordinal:{item.ordinal}")
            imports[dll] = names
    for dll in imports:
        check(bool(ALLOWED_IMPORT.fullmatch(dll)), f"unexpected imported module: {dll}")
        check("xinput" not in dll.lower(), f"proxy imports an XInput module: {dll}")
    check(bool(imports), "import table is empty")

    security_size = pe.OPTIONAL_HEADER.DATA_DIRECTORY[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_SECURITY"]].Size
    timestamp = dt.datetime.fromtimestamp(pe.FILE_HEADER.TimeDateStamp, tz=dt.timezone.utc).isoformat()
    result = {
        "file": str(args.dll.resolve()),
        "size": len(data),
        "sha256": digest,
        "machine": hex(machine),
        "optional_magic": hex(magic),
        "linker_version": f"{pe.OPTIONAL_HEADER.MajorLinkerVersion}.{pe.OPTIONAL_HEADER.MinorLinkerVersion}",
        "pe_timestamp_utc": timestamp,
        "image_size": hex(pe.OPTIONAL_HEADER.SizeOfImage),
        "dll_characteristics": hex(dll_chars),
        "authenticode_size": security_size,
        "named_exports": named,
        "unnamed_exports": sorted(unnamed),
        "imports": {dll: len(names) for dll, names in imports.items()},
        "import_function_count": sum(len(names) for names in imports.values()),
        "checks_passed": not errors,
        "errors": errors,
    }

    print(f"file: {args.dll}")
    print(f"size: {len(data)} bytes")
    print(f"sha256: {digest}")
    print(f"machine: {hex(machine)} (AMD64); optional header: {hex(magic)}")
    print(f"linker: {result['linker_version']}; PE timestamp: {timestamp}")
    print(f"named exports: {len(named)}; ordinal-only exports: {sorted(unnamed)}")
    print(f"imports: {len(imports)} modules / {result['import_function_count']} functions")
    print("import modules: " + ", ".join(sorted(imports)))
    print(f"authenticode directory size: {security_size}" + (" (unsigned)" if security_size == 0 else ""))
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        print("RESULT: FAIL")
    else:
        print("RESULT: PASS")

    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return 0 if not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())
