# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Deterministic 2.7 fixtures and native snapshots. Compile only, never execute."""
from __future__ import print_function
import argparse
import hashlib
import io
import json
import marshal
import os
import subprocess
import sys
PROCESS_FLAGS = 0x08000000 if os.name == "nt" else 0
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import compare_code as oracle


def write(path, data):
    parent = os.path.dirname(path)
    if not os.path.isdir(parent):
        os.makedirs(parent)
    with open(path, "wb") as stream:
        stream.write(data if isinstance(data, bytes) else data.encode("utf-8"))


def read(path):
    with open(path, "rb") as stream:
        return stream.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=os.path.join(HERE, "py27"))
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--console")
    parser.add_argument("--work")
    parser.add_argument("--update-snapshots", action="store_true")
    args = parser.parse_args()
    if not oracle.PY2 or sys.version_info[:2] != (2, 7) or sys.flags.optimize:
        parser.error("requires CPython 2.7 with optimization 0 (-E -s -B)")
    if args.console and not args.work:
        parser.error("--console requires --work for all native outputs")
    root = os.path.abspath(args.root)
    sources = os.path.join(root, "src")
    rows, errors = [], []
    expected = set()
    for folder, dirs, names in os.walk(sources):
        dirs.sort()
        for name in sorted(names):
            if not name.endswith(".py"):
                continue
            path = os.path.join(folder, name)
            relative = os.path.relpath(path, sources).replace(os.sep, "/")
            data = read(path)
            code = oracle.compile_source(data, "py27/src/" + relative)
            content = oracle.MAGIC_NUMBER + b"\x00" * 4 + marshal.dumps(code)
            destination = os.path.join(root, "compiled", "py27", relative[:-3] + ".pyc")
            expected.add(os.path.normcase(os.path.abspath(destination)))
            if args.check:
                if not os.path.isfile(destination) or read(destination) != content:
                    errors.append("stale pyc: " + relative)
            else:
                write(destination, content)
            row = {"source": relative, "source_sha256": hashlib.sha256(data).hexdigest(),
                   "pyc_sha256": hashlib.sha256(content).hexdigest(), "flags": code.co_flags,
                   "settings": {"mode": "exec", "optimize": 0, "dont_inherit": True, "flags": 0}}
            if args.console:
                output = os.path.join(os.path.abspath(args.work), relative)
                intended = os.path.normcase(os.path.realpath(args.work)) + os.sep
                if not os.path.normcase(os.path.realpath(output)).startswith(intended):
                    raise ValueError("snapshot output escaped its work root")
                write(output + ".placeholder", b"")
                if os.path.isfile(output):
                    os.remove(output)
                process = subprocess.Popen([args.console, destination, "--report", "--output", output],
                                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=PROCESS_FLAGS)
                expired = []
                def kill():
                    expired.append(True)
                    try:
                        process.kill()
                    except OSError:
                        pass
                timer = threading.Timer(30, kill)
                timer.daemon = True
                timer.start()
                try:
                    stdout, stderr = process.communicate()
                finally:
                    timer.cancel()
                if expired:
                    errors.append(relative + ": native timeout")
                write(output + ".stdout", stdout)
                write(output + ".stderr", stderr)
                unit = None
                for line in (stdout + b"\n" + stderr).splitlines():
                    if line.startswith(b"{"):
                        unit = json.loads(line.decode("utf-8"))
                emitted = os.path.isfile(output) and (os.path.getsize(output) > 0 or unit is not None or process.returncode == 0)
                snapshot = {"exit": process.returncode, "emitted": emitted, "unit": unit,
                            "source": read(output).decode("utf-8") if emitted else "",
                            "status": "unsupported_input" if not emitted and unit is None else "fallback"}
                if unit is None and (emitted or process.returncode != 1):
                    errors.append(relative + ": missing explicit native unit report")
                    snapshot["status"] = "protocol_failure"
                if unit is not None and not emitted:
                    errors.append(relative + ": missing emitted source")
                    snapshot["status"] = "protocol_failure"
                if emitted:
                    result = oracle.compare_paths(destination, output, flags=0, unit=unit)
                    if unit is not None:
                        snapshot["status"] = result["status"]
                    if result["status"] not in ("verified", "incomplete"):
                        errors.append(relative + ": " + result["status"])
                if process.returncode not in (0, 1, 2):
                    errors.append(relative + ": native crash")
                saved = os.path.join(root, "expected", "py27", relative[:-3] + ".json")
                rendered = (json.dumps(snapshot, sort_keys=True, indent=2) + "\n").encode("utf-8")
                if args.update_snapshots:
                    write(saved, rendered)
                elif not os.path.isfile(saved) or read(saved) != rendered:
                    errors.append("stale snapshot: " + relative)
                row["snapshot_status"] = snapshot["status"]
            rows.append(row)
    for folder, _, names in os.walk(os.path.join(root, "compiled", "py27")):
        for name in names:
            path = os.path.normcase(os.path.abspath(os.path.join(folder, name)))
            if name.endswith(".pyc") and path not in expected:
                errors.append("extra pyc: " + path)
    inventory = {"interpreter": {"release": sys.version.split()[0], "magic": oracle.fingerprint()["magic"]},
                 "header_bytes": 8, "files": [{k: v for k, v in row.items() if k != "snapshot_status"} for row in rows]}
    manifest = os.path.join(root, "manifest.json")
    rendered = (json.dumps(inventory, sort_keys=True, indent=2) + "\n").encode("utf-8")
    if args.check:
        if not os.path.isfile(manifest) or read(manifest) != rendered:
            errors.append("stale manifest")
    else:
        write(manifest, rendered)
    print(json.dumps({"fixtures": len(rows), "errors": errors, "snapshots": args.console is not None,
                      "interpreter": oracle.fingerprint()}, sort_keys=True))
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
