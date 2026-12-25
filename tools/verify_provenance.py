#!/usr/bin/env python3
"""Verify the published binary provenance and compare a fresh source build."""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import struct
import sys

V101_SHA256 = "EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423"
PUBLISHED_SHA256 = "804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304"
PUBLISHED_SIZE = 184320
# Upstream v1.0.1 -> ribai303 full-detail: NOP the IAT call and select WGI only.
PATCH = {
    0x422: (0xE8, 0x90), 0x423: (0xA9, 0x90), 0x424: (0x4E, 0x90),
    0x425: (0x00, 0x90), 0x426: (0x00, 0x90), 0x2902C: (0x00, 0x02),
}


def digest(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def ranges(a: bytes, b: bytes) -> list[tuple[int, int]]:
    out: list[tuple[int, int]] = []
    start = prev = None
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            if start is None:
                start = prev = i
            elif i == prev + 1:
                prev = i
            else:
                out.append((start, prev))
                start = prev = i
    if start is not None:
        out.append((start, prev))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--published", type=pathlib.Path, default=pathlib.Path("xinput1_3.dll"))
    parser.add_argument("--upstream-v101", type=pathlib.Path)
    parser.add_argument("--source-build", type=pathlib.Path)
    parser.add_argument("--json-out", type=pathlib.Path)
    args = parser.parse_args()

    errors: list[str] = []
    published = args.published.read_bytes()
    pub_sha = hashlib.sha256(published).hexdigest().upper()
    if pub_sha != PUBLISHED_SHA256:
        errors.append(f"published SHA-256 changed: {pub_sha}")
    if len(published) != PUBLISHED_SIZE:
        errors.append(f"published size changed: {len(published)}")

    report = {
        "published": {"path": str(args.published), "size": len(published), "sha256": pub_sha},
        "expected_published_sha256": PUBLISHED_SHA256,
        "provenance": None,
        "source_build": None,
        "errors": errors,
    }

    if args.upstream_v101:
        upstream = args.upstream_v101.read_bytes()
        up_sha = hashlib.sha256(upstream).hexdigest().upper()
        if up_sha != V101_SHA256:
            errors.append(f"upstream v1.0.1 SHA-256 mismatch: {up_sha}")
        if len(upstream) != len(published):
            errors.append("upstream v1.0.1 and published files have different sizes")
        diffs = range(0)
        if len(upstream) == len(published):
            diffs = ranges(upstream, published)
            diff_offsets = {i for first, last in diffs for i in range(first, last + 1)}
            if diff_offsets != set(PATCH):
                errors.append(f"unexpected published diff offsets: {sorted(diff_offsets)}")
            for offset, (before, after) in PATCH.items():
                if upstream[offset] != before or published[offset] != after:
                    errors.append(f"unexpected patch bytes at 0x{offset:X}")
            if upstream[0x29024] != 0x01 or published[0x29024] != 0x01:
                errors.append("full-detail suppressXInput byte is not enabled")
            backend = struct.unpack_from("<i", published, 0x2902C)[0]
            if backend != 2:
                errors.append(f"published backend is {backend}, expected 2 (WGI only)")
        report["provenance"] = {
            "path": str(args.upstream_v101),
            "sha256": up_sha,
            "difference_count": sum(last - first + 1 for first, last in diffs),
            "difference_ranges": [[hex(first), hex(last)] for first, last in diffs],
        }

    if args.source_build:
        built = args.source_build.read_bytes()
        built_sha = hashlib.sha256(built).hexdigest().upper()
        compared_size = min(len(built), len(published))
        source_diffs = ranges(built[:compared_size], published[:compared_size])
        size_delta = len(built) - len(published)
        common_diff_count = sum(last - first + 1 for first, last in source_diffs)
        source_diff_count = (
            common_diff_count + abs(size_delta)
        )
        report["source_build"] = {
            "path": str(args.source_build),
            "size": len(built),
            "sha256": built_sha,
            "byte_identical": built == published,
            "size_delta": size_delta,
            "common_prefix_compared_size": compared_size,
            "common_prefix_difference_count": common_diff_count,
            "difference_count": source_diff_count,
            "difference_range_count": len(source_diffs),
            "first_difference_ranges": [[hex(first), hex(last)] for first, last in source_diffs[:20]],
        }
        print(f"source build: {built_sha} ({len(built)} bytes; size delta {size_delta:+d})")
        print(f"source build byte-identical to published: {built == published}")
        print(f"source build differing bytes: {source_diff_count} (common prefix plus length delta); {len(source_diffs)} ranges in the common prefix")

    print(f"published: {pub_sha} ({len(published)} bytes)")
    if report["provenance"]:
        print(f"upstream v1.0.1 verified: {V101_SHA256}")
        print("full-detail delta: 6 bytes (IAT call NOP x5, backend = 2)")
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        print("RESULT: FAIL")
    else:
        print("RESULT: PASS")

    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
