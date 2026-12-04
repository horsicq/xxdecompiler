# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Generate deterministic, hash-based fixtures with this interpreter only."""
import argparse
import sys
if sys.version_info[:2] == (2, 7):
    import os
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import make_py27_fixtures
    sys.exit(make_py27_fixtures.main())
import importlib.util
import json
import marshal
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent / "fixtures"


def fixture_bytes(source, relative):
    code = compile(source, relative, "exec", dont_inherit=True, optimize=0)
    return (importlib.util.MAGIC_NUMBER + (3).to_bytes(4, "little") +
            importlib.util.source_hash(source) + marshal.dumps(code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    if sys.implementation.name != "cpython" or sys.version_info[:2] not in ((3, 10), (3, 11), (3, 12), (3, 13)):
        parser.error("requires CPython 3.10-3.13")
    release = "py%d%d" % sys.version_info[:2]
    dest = args.root / "compiled" / release
    count, skipped, errors = 0, [], []
    expected = set()
    for src in sorted((args.root / "src").rglob("*.py")):
        data = src.read_bytes()
        match = re.search(b"^# min-python: ([0-9]+)[.]([0-9]+)", data, re.M)
        if match and tuple(map(int, match.groups())) > sys.version_info[:2]:
            skipped.append(src.relative_to(args.root).as_posix())
            continue
        rel = src.relative_to(args.root / "src")
        out = dest / rel.with_suffix(".pyc")
        expected.add(out)
        content = fixture_bytes(data, "fixtures/src/" + rel.as_posix())
        if args.check:
            if not out.exists() or out.read_bytes() != content:
                errors.append(out.relative_to(args.root).as_posix())
        else:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(content)
        count += 1
    if args.check:
        errors += [p.relative_to(args.root).as_posix() for p in dest.rglob("*.pyc") if p not in expected]
    else:
        (args.root / "expected" / release).mkdir(parents=True, exist_ok=True)
    print(json.dumps({"release": release, "fixtures": count, "skipped": skipped,
                      "stale": errors, "mode": "check" if args.check else "generate"}, sort_keys=True))
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
