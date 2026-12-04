# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Parallel, compile-only corpus sweeps with bounded per-file subprocesses.

Example: python -I sweep.py --console cxdecompiler.exe --python python.exe
  --corpus fixtures --corpus stdlib --corpus upstream --output BUILD/sweep
All temporary and locally compiled upstream data stays below --output.
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import sysconfig
import time
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import make_fixtures
import make_manifest

MAX_OUTPUT = 16 * 1024 * 1024


def code_paths(code):
    paths, active = [], set()
    nodes = 0

    def visit(value, path, depth):
        nonlocal nodes
        nodes += 1
        if depth > oracle.MAX_DEPTH or len(paths) > 100000 or nodes > oracle.MAX_NODES:
            raise ValueError("code object traversal limit")
        if type(value) not in (types.CodeType, tuple, frozenset):
            return
        if id(value) in active:
            raise ValueError("cyclic constant graph")
        active.add(id(value))
        if type(value) is types.CodeType:
            paths.append(path)
            children = value.co_consts
        else:
            children = value
        for index, child in enumerate(children):
            visit(child, path + ": co_consts[%d]" % index +
                  (" -> " + getattr(child, "co_qualname", child.co_name) if type(child) is types.CodeType else ""), depth + 1)
        active.remove(id(value))
    visit(code, "<module>", 0)
    return paths


def worker(args):
    """Only this mode touches marshal, always in the selected interpreter."""
    result = {}
    try:
        if args.source:
            with open(args.source, "rb") as stream:
                source = stream.read(oracle.MAX_BYTES + 1)
            if len(source) > oracle.MAX_BYTES:
                raise ValueError("source size limit")
            content = make_fixtures.fixture_bytes(source, args.filename)
            Path(args.pyc).write_bytes(content)
        code = oracle.load_pyc(args.pyc)
        result = {"status": "ready", "code_paths": code_paths(code)}
    except SyntaxError as exc:
        result = {"status": "input_does_not_compile", "reason": str(exc), "code_paths": []}
    except (OSError, ValueError, EOFError, TypeError, MemoryError, RecursionError, SystemError) as exc:
        result = {"status": "invalid_input", "reason": str(exc), "code_paths": []}
    Path(args.result).write_text(json.dumps(result), encoding="utf-8")
    return 0


def parse_output(args):
    """Compile fallback module text for syntax only, never run its code."""
    try:
        content = Path(args.source).read_bytes()
        if len(content) > oracle.MAX_BYTES:
            raise ValueError("source output size limit")
        compile(content, args.filename, "exec", dont_inherit=True)
        result = {"status": "parses"}
    except (SyntaxError, ValueError, MemoryError, RecursionError) as exc:
        result = {"status": "does_not_compile", "reason": str(exc)}
    Path(args.result).write_text(json.dumps(result), encoding="utf-8")
    return 0


def run_process(command, timeout, log):
    # Redirect stdout/stderr to disk so corpus diagnostics do not accumulate
    # in memory. Never invoke a shell or execute generated Python source.
    with log.open("wb") as stream:
        completed = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT,
                                   timeout=timeout, check=False, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if log.stat().st_size > MAX_OUTPUT:
        raise ValueError("subprocess diagnostic output limit")
    return completed.returncode, log.read_text(encoding="utf-8", errors="replace")


def probe(python, timeout):
    command = [python, "-I", "-B", str(Path(__file__).resolve()), "--fingerprint"]
    proc = subprocess.run(command, capture_output=True, timeout=timeout, check=True, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    result = json.loads(proc.stdout)
    if result["implementation"] != "cpython" or result["release"].split(".")[:2] not in [["3", str(i)] for i in range(10, 14)]:
        raise ValueError("only installed CPython 3.10-3.13 can verify")
    return result


def sweep_one(item, python, console, work, timeout, fingerprint, verify_code_objects=True):
    started = time.monotonic()
    identity, path, entry = item
    folder = work / hashlib.sha256(identity.encode()).hexdigest()[:24]
    folder.mkdir(parents=True, exist_ok=True)
    output, metadata = folder / "source.py", folder / "input.json"
    pyc = path if path.suffix == ".pyc" else folder / "input.pyc"
    result = {"path": identity, "sha256": make_manifest.sha256(path.read_bytes()),
              "status": "not_checked", "reason": None, "code_objects": [],
              "duplicate_of": entry.get("duplicate_of"),
              "compile_settings": entry.get("compile_settings")}
    result["challenge_lists"] = [name for name in ("bug36", "bug37", "bug38", "looping", "branching", "exception", "comprehension")
                                 if "/simple_source/" + name + "/" in identity]
    try:
        if path.suffix == ".pyc":
            dialect, magic, release = make_manifest.identify(path.read_bytes()[:4])
            if dialect != "cpython" or magic != fingerprint["magic"]:
                result.update(reason="unsupported dialect" if dialect in ("python1", "pypy") else
                              "no matching interpreter for magic " + str(magic), release=release, dialect=dialect)
                return result
        command = [python, "-I", "-B", str(Path(__file__).resolve()), "--worker",
                   "--pyc", str(pyc), "--result", str(metadata), "--filename", identity]
        if path.suffix == ".py":
            command += ["--source", str(path)]
        rc, diagnostic = run_process(command, timeout, folder / "compile.log")
        if rc or not metadata.exists():
            result.update(status="failed", reason="compile worker failed: " + diagnostic[:1000])
            return result
        meta = json.loads(metadata.read_text(encoding="utf-8"))
        if meta["status"] != "ready":
            result.update(status=meta["status"], reason=meta.get("reason"))
            return result
        result["code_objects"] = [{"path": p, "status": "not_checked", "reason": "no structured output"}
                                  for p in meta["code_paths"]]
        if output.exists():
            output.unlink()  # Remove only this file, never a tree or input.
        rc, diagnostic = run_process([console, str(pyc), "--syntax", "source", "--report", "--output", str(output)],
                                     timeout, folder / "decompile.log")
        if rc < 0 or rc >= 0x80000000:
            result.update(status="failed", reason="console crashed: " + str(rc))
            return result
        if rc != 0 or not output.exists() or not output.stat().st_size:
            result.update(status="no_structured_output", reason="no structured output", console_exit=rc,
                          diagnostic=diagnostic[:1000])
            # A future incomplete module must never be called verified.
            if rc == 2 and output.exists() and output.stat().st_size:
                reports = [json.loads(line) for line in diagnostic.splitlines() if line.startswith('{')]
                if not reports:
                    result.update(status="failed", reason="missing unit report")
                    return result
                unit = reports[-1]
                result["unit"] = {key: unit[key] for key in ("complete", "structured", "fallback", "failed")}
                result["unit_code_objects"] = unit["code_objects"]
                result["code_objects"] = [dict(row, path=meta["code_paths"][i] if i<len(meta["code_paths"]) else "code[%d]: %s" % (i, row["qualified_name"]),
                                                    status=row["outcome"])
                                          for i, row in enumerate(unit["code_objects"])]
                check = folder / "parse.json"
                parse_rc, parse_log = run_process([python, "-I", "-B", str(Path(__file__).resolve()), "--parse-output",
                                                  "--source", str(output), "--filename", identity, "--result", str(check)],
                                                 timeout, folder / "parse.log")
                if parse_rc or not check.exists():
                    result.update(status="failed", reason="output parse worker failed: " + parse_log[:1000])
                else:
                    parsed = json.loads(check.read_text(encoding="utf-8"))
                    result.update(status="incomplete" if parsed["status"] == "parses" else parsed["status"],
                                  reason=parsed.get("reason", "console reports incomplete module"),
                                  output_parses=parsed["status"] == "parses")
                    settings = entry.get("compile_settings") or {}
                    if parsed["status"] == "parses" and unit["structured"] and verify_code_objects:
                        if path.suffix == ".pyc" and settings.get("optimize") is None:
                            for row in result["code_objects"]:
                                if row["outcome"] == "structured":
                                    row.update(status="not_checked", reason="original compile settings unknown")
                        else:
                            unit_path = folder / "unit.json"
                            unit_path.write_text(json.dumps(unit), encoding="utf-8")
                            comparison = [python, "-I", "-B", str(HERE / "compare_code.py"),
                                          "--original", str(pyc), "--source", str(output), "--json",
                                          "--unit-report", str(unit_path), "--optimize", str(settings.get("optimize") or 0),
                                          "--flags", str(settings.get("flags") or 0), "--mode", settings.get("mode") or "exec"]
                            _, comparison_log = run_process(comparison, timeout, folder / "compare.log")
                            compared = json.loads(next(line for line in reversed(comparison_log.splitlines()) if line.startswith('{')))
                            result.update(status=compared["status"], reason=compared.get("reason"))
                            known = {row["path"]: row for row in compared.get("code_objects", [])}
                            for row in result["code_objects"]:
                                checked = known.get(row["path"])
                                if checked:
                                    row.update(status=checked["status"], reason=checked["reason"])
            return result
        if output.stat().st_size > oracle.MAX_BYTES:
            raise ValueError("source output size limit")
        reports = [json.loads(line) for line in diagnostic.splitlines() if line.startswith('{')]
        if not reports:
            raise ValueError("missing complete unit report")
        unit = reports[-1]
        result["unit"] = {key: unit[key] for key in ("complete", "structured", "fallback", "failed")}
        result["unit_code_objects"] = unit["code_objects"]
        comparison = [python, "-I", "-B", str(HERE / "compare_code.py"),
                      "--original", str(pyc), "--source", str(output), "--json"]
        settings = entry.get("compile_settings", {})
        if path.suffix == ".pyc" and settings.get("optimize") is None:
            check = folder / "parse.json"
            parse_rc, parse_log = run_process([python, "-I", "-B", str(Path(__file__).resolve()), "--parse-output",
                                              "--source", str(output), "--filename", identity, "--result", str(check)],
                                             timeout, folder / "parse.log")
            if parse_rc or not check.exists():
                result.update(status="failed", reason="output parse worker failed: " + parse_log[:1000])
                return result
            parsed = json.loads(check.read_text(encoding="utf-8"))
            if parsed["status"] != "parses":
                result.update(status=parsed["status"], reason=parsed.get("reason"))
                for row in result["code_objects"]:
                    row.update(status=parsed["status"], reason=parsed.get("reason"))
                return result
            result.update(status="not_checked", reason="original compile settings unknown")
            for row in result["code_objects"]:
                row.update(reason="original compile settings unknown", outcome="structured")
            return result
        comparison += ["--optimize", str(settings.get("optimize") or 0),
                       "--flags", str(settings.get("flags") or 0), "--mode", settings.get("mode") or "exec"]
        rc, diagnostic = run_process(comparison, timeout, folder / "compare.log")
        compared = json.loads(next(line for line in reversed(diagnostic.splitlines()) if line.startswith('{')))
        result.update(status=compared["status"], reason=compared.get("reason"))
        known = {row["path"]: row for row in compared.get("code_objects", [])}
        result["code_objects"] = [known.get(p, {"path": p, "status": "mismatch", "reason": "missing child"})
                                  for p in meta["code_paths"]]
    except subprocess.TimeoutExpired:
        result.update(status="timeout", reason="per-file subprocess timeout")
    except (OSError, ValueError, TypeError, KeyError, StopIteration) as exc:
        result.update(status="failed", reason=str(exc))
    finally:
        result["seconds"] = round(time.monotonic() - started, 6)
    return result


def summarize(rows):
    unique = {}
    for row in rows:
        unique.setdefault(row["sha256"], row)
    return {"modules": dict(sorted(collections.Counter(r["status"] for r in rows).items())),
            "code_objects": dict(sorted(collections.Counter(c["status"] for r in rows for c in r["code_objects"]).items())),
            "unique_modules": dict(sorted(collections.Counter(r["status"] for r in unique.values()).items())),
            "unique_code_objects": dict(sorted(collections.Counter(c["status"] for r in unique.values() for c in r["code_objects"]).items())),
            "duplicate_modules": len(rows) - len(unique),
            "complete_units": sum(bool(row.get("unit", {}).get("complete")) for row in rows),
            "incomplete_units": sum("unit" in row and not row["unit"]["complete"] for row in rows),
            "unit_code_objects": dict(sorted(collections.Counter(c["outcome"] for row in rows
                                            for c in row.get("unit_code_objects", [])).items())),
            "challenge_lists": {name: dict(collections.Counter(row["status"] for row in rows if name in row.get("challenge_lists", [])))
                                for name in ("bug36", "bug37", "bug38", "looping", "branching", "exception", "comprehension")},
            "code_object_counts_unknown": sum(not r["code_objects"] for r in rows),
            "reasons": dict(sorted(collections.Counter(r["reason"] for r in rows if r["reason"]).items()))}


RANK = {"verified": 4, "not_checked": 2, "incomplete": 1, "no_structured_output": 1,
        "fallback": 2, "structured": 4,
        "input_does_not_compile": 0, "mismatch": 0, "does_not_compile": 0,
        "invalid_input": 0, "failed": 0, "timeout": 0}


def compare_reports(current, previous):
    def flatten(report):
        modules, objects = {}, {}
        for run in report["runs"]:
            prefix = run["release"] + "/" + run["corpus"] + "/"
            for row in run["results"]:
                key = prefix + row["path"]
                modules[key] = row["status"]
                for child in row["code_objects"]:
                    objects[key + "::" + child["path"]] = child["status"]
        return modules, objects
    gains, losses = [], []
    for kind, now, old in zip(("module", "code_object"), flatten(current), flatten(previous)):
        for key in sorted(old.keys() | now.keys()):
            before, after = old.get(key), now.get(key)
            if before is not None and (after is None or RANK.get(after, 0) < RANK.get(before, 0)):
                losses.append({"kind": kind, "path": key, "before": before, "after": after})
            elif after is not None and (before is None or RANK.get(after, 0) > RANK.get(before, 0)):
                gains.append({"kind": kind, "path": key, "before": before, "after": after})
    return {"gains": gains, "losses": losses}


def report_text(report):
    lines = ["Python structured-source sweep", "Compilation and comparison only; input is never executed."]
    for run in report["runs"]:
        lines += ["", run["release"] + " / " + run["corpus"],
                  "Interpreter: " + json.dumps(run["interpreter"], sort_keys=True),
                  "Manifest SHA-256: " + run["manifest_sha256"],
                  "Modules: " + json.dumps(run["counts"]["modules"], sort_keys=True),
                  "Code objects: " + json.dumps(run["counts"]["code_objects"], sort_keys=True),
                  "Native code outcomes: " + json.dumps(run["counts"].get("unit_code_objects", {}), sort_keys=True),
                  "Unit completeness: " + json.dumps({"complete": run["counts"].get("complete_units", 0),
                                                      "incomplete": run["counts"].get("incomplete_units", 0)}, sort_keys=True),
                  "Challenge lists: " + json.dumps(run["counts"].get("challenge_lists", {}), sort_keys=True),
                  "Unique modules: " + json.dumps(run["counts"].get("unique_modules", {}), sort_keys=True),
                  "Unique code objects: " + json.dumps(run["counts"].get("unique_code_objects", {}), sort_keys=True),
                  "Unknown code-object counts: " + str(run["counts"]["code_object_counts_unknown"]),
                  "Reasons: " + json.dumps(run["counts"]["reasons"], sort_keys=True)]
    if "comparison" in report:
        lines += ["", "Gains: " + str(len(report["comparison"]["gains"])),
                  "Losses: " + str(len(report["comparison"]["losses"]))]
        for change in report["comparison"]["gains"] + report["comparison"]["losses"]:
            lines.append(json.dumps(change, sort_keys=True))
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--console")
    parser.add_argument("--python", action="append", default=[])
    parser.add_argument("--corpus", action="append", choices=("fixtures", "stdlib", "upstream"), default=[])
    parser.add_argument("--fixtures", type=Path, default=HERE / "fixtures")
    parser.add_argument("--upstream", type=Path, default=make_manifest.UPSTREAM)
    parser.add_argument("--manifests", type=Path, default=HERE / "manifests")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--verify-code-objects", action=argparse.BooleanOptionalAction, default=True,
                        help="verify structured parts of incomplete modules; default on")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    parser.add_argument("--timeout", type=float, default=30)
    parser.add_argument("--limit", type=int, default=0, help="explicit smoke-test limit; zero means entire corpus")
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--parse-output", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--fingerprint", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--source", help=argparse.SUPPRESS)
    parser.add_argument("--pyc", help=argparse.SUPPRESS)
    parser.add_argument("--result", help=argparse.SUPPRESS)
    parser.add_argument("--filename", default="<corpus>", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.fingerprint:
        print(json.dumps(dict(oracle.fingerprint(), stdlib=sysconfig.get_path("stdlib"))))
        return 0
    if args.worker:
        return worker(args)
    if args.parse_output:
        return parse_output(args)
    if not args.console or not args.python or not args.output or not 1 <= args.jobs <= 12 or args.timeout <= 0 or args.limit < 0:
        parser.error("require --console, --python, --output, 1..12 jobs, positive timeout and nonnegative limit")
    args.output.mkdir(parents=True, exist_ok=True)
    report = {"schema": 1, "runs": [], "scope": {"limit": args.limit, "timeout": args.timeout, "jobs": args.jobs},
              "not_checked_releases": ["3.6", "3.7", "3.8", "3.9", "3.14"],
              "verify_code_objects": args.verify_code_objects}
    for python in args.python:
        info = probe(python, args.timeout)
        release = ".".join(info["release"].split(".")[:2])
        for corpus in args.corpus or ["fixtures", "stdlib", "upstream"]:
            if corpus == "stdlib":
                root = Path(info["stdlib"])
                entries = [{"path": p.relative_to(root).as_posix(), "sha256": make_manifest.sha256(p.read_bytes()),
                            "compile_settings": {"mode": "exec", "optimize": 0, "flags": 0, "dont_inherit": True}}
                           for p in sorted(root.rglob("*.py")) if "site-packages" not in p.parts and "__pycache__" not in p.parts]
                manifest = {"schema": 1, "files": entries}
                raw_manifest = (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode()
            else:
                root = args.fixtures if corpus == "fixtures" else args.upstream
                raw_manifest = (args.manifests / (corpus + ".json")).read_bytes()
                manifest = json.loads(raw_manifest)
                entries = [e for e in manifest["files"] if
                           (e["path"].startswith("compiled/py" + release.replace(".", "") + "/") and e["path"].endswith(".pyc")
                            if corpus == "fixtures" else e["path"].endswith(".pyc") or e["admitted_source"])]
            label = "py" + release.replace(".", "") + "-" + corpus
            (args.output / (label + "-manifest.json")).write_bytes(raw_manifest)
            # Refuse a stale manifest, rather than quietly measuring different inputs.
            items = []
            for entry in entries[:args.limit or None]:
                path = root / entry["path"]
                if make_manifest.sha256(path.read_bytes()) != entry["sha256"]:
                    raise ValueError("stale manifest: " + entry["path"])
                items.append((entry["path"], path, entry))
            work = args.output / "work" / label
            with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
                futures = [pool.submit(sweep_one, item, python, args.console, work, args.timeout, info, args.verify_code_objects) for item in items]
                rows = sorted((f.result() for f in concurrent.futures.as_completed(futures)), key=lambda r: r["path"])
            run = {"release": release, "corpus": corpus, "interpreter": info,
                   "manifest_sha256": make_manifest.sha256(raw_manifest), "results": rows, "counts": summarize(rows)}
            report["runs"].append(run)
            single = dict(report, runs=[run])
            (args.output / (label + ".json")).write_text(json.dumps(single, indent=2, sort_keys=True) + "\n", encoding="utf-8")
            (args.output / (label + ".txt")).write_text(report_text(single), encoding="utf-8")
            print(label + ": " + json.dumps(run["counts"]["modules"], sort_keys=True), flush=True)
    if args.compare:
        report["comparison"] = compare_reports(report, json.loads(args.compare.read_text(encoding="utf-8")))
    (args.output / "summary.json").write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    (args.output / "summary.txt").write_text(report_text(report), encoding="utf-8")
    return int(bool(report.get("comparison", {}).get("losses")) or any(
        r["status"] in ("mismatch", "does_not_compile", "failed", "timeout", "invalid_input")
        for run in report["runs"] for r in run["results"]))


if __name__ == "__main__":
    sys.exit(main())
