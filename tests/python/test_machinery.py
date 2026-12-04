# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Boundary, fixture, manifest and sweep tests. No input is executed."""
import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import compare_code as oracle
import make_fixtures
import make_manifest
import sweep


class Machinery(unittest.TestCase):
    def test_magic(self):
        for magic, dialect, release in [(48, "pypy", "3.2"), (62218, "pypy", "2.7"),
                                        (256, "pypy", "3.8"), (20121, "python1", "1.5"),
                                        (3495, "cpython", "3.11")]:
            self.assertEqual(make_manifest.identify(magic.to_bytes(2, "little") + b"\r\n")[::2], (dialect, release))
        self.assertEqual(make_manifest.identify(b"bad!")[0], "unknown")
        self.assertEqual(make_manifest.identify(b"")[0], "unknown")
        self.assertEqual(make_manifest.identify(bytes.fromhex("02999900"))[::2], ("python1", "1.0"))
        self.assertEqual(make_manifest.identify(bytes.fromhex("03999900"))[::2], ("python1", "1.1-1.2"))

    def test_manifest(self):
        with tempfile.TemporaryDirectory(dir=WORK) as folder:
            root = Path(folder)
            for project in ("decompile3", "uncompyle6"):
                src = root / project / "simple_source" / "sample.py"
                src.parent.mkdir(parents=True)
                src.write_bytes(b"x=1\n")
                (src.parent / "sample.pyc").write_bytes(make_fixtures.fixture_bytes(src.read_bytes(), "sample.py"))
            result = make_manifest.inventory(root)
            rows = result["files"]
            self.assertEqual(len(rows), 4)
            self.assertEqual(sum(bool(r["duplicate_of"]) for r in rows), 2)
            self.assertEqual(sum(r["admitted_source"] for r in rows), 2)
            self.assertTrue(all(r["paired_source"] for r in rows if r["path"].endswith(".pyc")))
            self.assertFalse(make_manifest.admitted_source(Path("pycdc/run_tests.py")))
            self.assertFalse(make_manifest.admitted_source(Path("pycdc/tokenized/test.py")))
            self.assertFalse(make_manifest.admitted_source(Path("uncompyle6/add-test.py")))
            self.assertEqual(result, make_manifest.inventory(root))

    def test_fixture_and_code_counts(self):
        source = b"def f(x=1):\n return lambda: x\n"
        self.assertEqual(make_fixtures.fixture_bytes(source, "x.py"), make_fixtures.fixture_bytes(source, "x.py"))
        code = compile(source, "x.py", "exec", dont_inherit=True)
        self.assertEqual(len(sweep.code_paths(code)), 3)
        self.assertEqual([r["path"] for r in oracle.compare_objects(code, code)["code_objects"]], sweep.code_paths(code))

    def test_fixture_current_failures(self):
        with tempfile.TemporaryDirectory(dir=WORK) as folder:
            root = Path(folder)
            src = root / "src" / "normal" / "sample.py"
            src.parent.mkdir(parents=True)
            src.write_text("x=1\n", encoding="utf-8")
            command = [sys.executable, "-I", "-B", str(Path(make_fixtures.__file__).resolve()), "--root", str(root)]
            def run(arguments, expected):
                proc = subprocess.run(command + arguments, capture_output=True, timeout=10, check=False)
                self.assertEqual(proc.returncode, expected, proc.stderr)
            run([], 0)
            run(["--check"], 0)
            dest = root / "compiled" / ("py%d%d" % sys.version_info[:2]) / "normal" / "sample.pyc"
            content = dest.read_bytes()
            dest.write_bytes(content + b"junk")
            run(["--check"], 1)
            dest.write_bytes(content)
            extra = dest.with_name("extra.pyc")
            extra.write_bytes(content)
            run(["--check"], 1)
            extra.unlink()
            dest.unlink()
            run(["--check"], 1)
            run([], 0)
            src.write_text("x=2\n", encoding="utf-8")
            run(["--check"], 1)

    def test_comparison_losses(self):
        def report(status):
            return {"runs": [{"release": "3.13", "corpus": "fixtures", "results": [
                {"path": "x.pyc", "status": status, "code_objects": [{"path": "<module>", "status": status}]}]}]}
        verified, refused = report("verified"), report("no_structured_output")
        self.assertEqual(len(sweep.compare_reports(refused, verified)["losses"]), 2)
        self.assertEqual(len(sweep.compare_reports(verified, refused)["gains"]), 2)
        self.assertEqual(sweep.compare_reports(verified, verified), {"gains": [], "losses": []})
        self.assertEqual(len(sweep.compare_reports({"runs": []}, verified)["losses"]), 2)

    def test_unique_counts(self):
        rows = [{"sha256": "same", "status": "verified", "reason": None,
                 "code_objects": [{"status": "verified"}]} for _ in range(2)]
        result = sweep.summarize(rows)
        self.assertEqual(result["modules"], {"verified": 2})
        self.assertEqual(result["unique_modules"], {"verified": 1})
        self.assertEqual(result["unique_code_objects"], {"verified": 1})
        self.assertEqual(result["duplicate_modules"], 1)

    def test_sweep_failures(self):
        with tempfile.TemporaryDirectory(dir=WORK) as folder:
            root = Path(folder)
            path = root / "input.pyc"
            path.write_bytes(make_fixtures.fixture_bytes(b"x=1\n", "input.py"))
            item = ("input.pyc", path, {"compile_settings": {"optimize": 0}})

            def fake(command, timeout, log):
                if "--worker" in command:
                    result = Path(command[command.index("--result") + 1])
                    result.write_text(json.dumps({"status": "ready", "code_paths": ["<module>"]}))
                    return 0, ""
                return 2, "Invalid value for --syntax"

            with mock.patch.object(sweep, "run_process", side_effect=fake):
                row = sweep.sweep_one(item, sys.executable, "console", root / "work", 1, oracle.fingerprint())
                self.assertEqual(row["status"], "no_structured_output")
                self.assertEqual(len(row["code_objects"]), 1)
            with mock.patch.object(sweep, "run_process", side_effect=subprocess.TimeoutExpired("test", 1)):
                row = sweep.sweep_one(item, sys.executable, "console", root / "work", 1, oracle.fingerprint())
                self.assertEqual(row["status"], "timeout")
            path.write_bytes((48).to_bytes(2, "little") + b"\r\n")
            row = sweep.sweep_one(item, sys.executable, "console", root / "work", 1, oracle.fingerprint())
            self.assertEqual(row["status"], "not_checked")
            self.assertEqual(row["reason"], "unsupported dialect")

    def test_worker_compile_only(self):
        with tempfile.TemporaryDirectory(dir=WORK) as folder:
            root = Path(folder)
            source, pyc, result = root / "source.py", root / "code.pyc", root / "result.json"
            # If this test input were executed it would fail the test process.
            source.write_text("raise RuntimeError('must never execute')\n", encoding="utf-8")
            args = argparse.Namespace(source=str(source), pyc=str(pyc), result=str(result), filename="source.py")
            self.assertEqual(sweep.worker(args), 0)
            self.assertEqual(json.loads(result.read_text())["status"], "ready")
            source.write_text("x=(", encoding="utf-8")
            sweep.worker(args)
            self.assertEqual(json.loads(result.read_text())["status"], "input_does_not_compile")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--work-dir", type=Path, default=Path(__file__).resolve().parent / ".work")
    args, remaining = parser.parse_known_args()
    WORK = args.work_dir
    WORK.mkdir(parents=True, exist_ok=True)
    unittest.main(argv=[sys.argv[0]] + remaining)
