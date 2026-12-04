# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Inventory data by hash and headers; never imports upstream code or tools."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
UPSTREAM = HERE.parents[1] / "private_tests" / "python_upstream"
# Public CPython magic history, independently transcribed as release ranges.
# Development magics identify a release family, not a promise of support.
CPYTHON = [(11913, 11913, "1.3"), (5892, 5892, "1.4"),
           (20121, 20121, "1.5"), (50428, 50428, "1.6"),
           (50823, 50823, "2.0"), (60202, 60202, "2.1"), (60717, 60717, "2.2"),
           (62011, 62021, "2.3"), (62041, 62061, "2.4"), (62071, 62131, "2.5"),
           (62151, 62161, "2.6"), (62171, 62211, "2.7"),
           (3000, 3131, "3.0"), (3141, 3151, "3.1"), (3160, 3180, "3.2"),
           (3190, 3230, "3.3"), (3250, 3310, "3.4"), (3320, 3351, "3.5"),
           (3360, 3379, "3.6"), (3390, 3394, "3.7"), (3400, 3413, "3.8"),
           (3420, 3425, "3.9"), (3430, 3439, "3.10"), (3450, 3495, "3.11"),
           (3500, 3531, "3.12"), (3550, 3571, "3.13"), (3600, 3627, "3.14")]
PYPY = {62218: "2.7", 48: "3.2", 3187: "3.2", 64: "3.3", 112: "3.5", 160: "3.6",
        192: "3.6", 224: "3.7", 240: "3.7", 256: "3.8", 320: "3.9",
        336: "3.9", 384: "3.10", 416: "3.11"}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def identify(data):
    if len(data) < 4:
        return "unknown", None, None
    # Before 1.3 the four-byte magic did not end in CR/LF.
    if data[:4] == bytes.fromhex("02999900"):
        return "python1", data[:4].hex(), "1.0"
    if data[:4] == bytes.fromhex("03999900"):
        return "python1", data[:4].hex(), "1.1-1.2"
    magic = int.from_bytes(data[:2], "little")
    if data[2:4] != b"\r\n":
        return "unknown", data[:4].hex(), None
    if magic in PYPY:
        return "pypy", data[:4].hex(), PYPY[magic]
    for first, last, release in CPYTHON:
        if first <= magic <= last:
            return "python1" if release.startswith("1.") else "cpython", data[:4].hex(), release
    return "unknown", data[:4].hex(), None


def admitted_source(relative):
    parts = relative.parts
    return len(parts) > 2 and ((parts[0] in ("uncompyle6", "decompile3") and parts[1] == "simple_source") or
                               (parts[0] == "pycdc" and parts[1] == "input") or
                               (parts[0] == "pylingual" and parts[1] == "test"))


def inventory(root, own=False):
    paths = sorted(p for p in root.rglob("*") if p.is_file() and "__pycache__" not in p.parts)
    sources = collections.defaultdict(list)
    for path in paths:
        if path.suffix == ".py":
            sources[path.stem].append(path.relative_to(root).as_posix())
    hashes, rows = {}, []
    for path in paths:
        rel = path.relative_to(root)
        data = path.read_bytes()
        digest = sha256(data)
        dialect, magic, release = identify(data) if path.suffix == ".pyc" else (None, None, None)
        source = None
        candidates = []
        settings = {"mode": None, "optimize": None, "flags": None, "dont_inherit": None}
        if own and path.suffix in (".py", ".pyc"):
            settings = {"mode": "exec", "optimize": 0, "flags": 0, "dont_inherit": True}
            if path.suffix == ".py":
                dialect = "cpython"
            elif rel.parts[0] == "compiled":
                source = (Path("src") / Path(*rel.parts[2:])).with_suffix(".py").as_posix()
        elif path.suffix == ".pyc":
            stem = re.sub(r"\.cpython-\d+(?:\.opt-\d+)?$", "", path.stem)
            stem = re.sub(r"\.\d+\.\d+(?:\.\d+)?$", "", stem)
            candidates = [p for p in sources.get(stem, []) if p.split("/")[0] == rel.parts[0]]
            if len(candidates) == 1:
                source = candidates[0]
        row = {"path": rel.as_posix(), "sha256": digest, "size": len(data),
               "dialect": dialect, "magic": magic, "release": release,
               "paired_source": source, "source_candidates": candidates if source is None else [],
               "compile_settings": settings, "duplicate_of": hashes.get(digest),
               "admitted_source": path.suffix == ".py" and (own or admitted_source(rel))}
        hashes.setdefault(digest, rel.as_posix())
        rows.append(row)
    return {"schema": 1, "root": "fixtures" if own else "private_tests/python_upstream",
            "magic_notes": "magic hex is all four bytes; unknown stays unknown; Python 1.1-1.2 share magic; settings null means unknown",
            "files": rows}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixtures", type=Path, default=HERE / "fixtures")
    parser.add_argument("--upstream", type=Path, default=UPSTREAM)
    parser.add_argument("--output", type=Path, default=HERE / "manifests")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    failed = False
    for name, root, own in (("fixtures", args.fixtures, True), ("upstream", args.upstream, False)):
        result = inventory(root, own)
        text = json.dumps(result, indent=2, sort_keys=True, ensure_ascii=True) + "\n"
        out = args.output / (name + ".json")
        if args.check:
            failed |= not out.exists() or out.read_text(encoding="utf-8") != text
        else:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(text, encoding="utf-8", newline="\n")
        print(json.dumps({"manifest": name, "files": len(result["files"]),
                          "sha256": sha256(text.encode()), "check": args.check}))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
