# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Opaque-body oracle mutations and compile-only partial source regression."""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_source import write_pyc

# Branching finally suites keep these five bodies opaque after basic P8 support.
# The exact native counts and every creation-site mutation remain mandatory.
SOURCE = '''value = 7
@decorate
def unavailable(a: int = 2, /, *, key: str = "v") -> int:
    with guard:
        try:
            return action(a, key)
        finally:
            if guard: cleanup()
def sibling(x):
    return x + 9
def outer(token):
    @decorate
    def inner(x=3):
        with guard:
            try:
                return token + x
            finally:
                if guard: cleanup()
    return inner
class Unknown(Base, metaclass=Meta):
    with guard:
        try:
            member = action()
        finally:
            if guard: cleanup()
class Known:
    def unavailable_method(self, x):
        with guard:
            try:
                self.__private = x
                self.visible = x
            finally:
                if guard: cleanup()
    def good_method(self):
        return self.visible
    @classmethod
    def factory(cls, x):
        with guard:
            try:
                self = cls()
                self.extra = x
                return self
            finally:
                if guard: cleanup()
'''
STUB = '''value = 7
@decorate
def unavailable(a: int = 2, /, *, key: str = "v") -> int:
    ...
def sibling(x):
    return x + 9
def outer(token):
    @decorate
    def inner(x=3):
        ...
        if False:
            token
    return inner
class Unknown(Base, metaclass=Meta):
    ...
class Known:
    def unavailable_method(self, x):
        ...
        if False:
            self.__private = None
        if False:
            self.visible = None
    def good_method(self):
        return self.visible
    @classmethod
    def factory(cls, x):
        ...
        if False:
            self = None
        if False:
            self.extra = None
'''


def unit_report(code):
    rows = []
    def visit(value):
        rows.append({"outcome": "fallback" if value.co_name in ("unavailable", "inner", "Unknown", "unavailable_method", "factory") else "structured"})
        for child in value.co_consts:
            if type(child) is types.CodeType:
                visit(child)
    visit(code)
    return {"structured": sum(row["outcome"] == "structured" for row in rows), "code_objects": rows}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--driver", type=Path)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    original = compile(SOURCE, "partial-original", "exec", dont_inherit=True)
    unit = unit_report(original)
    outcomes = oracle.comparison_outcomes(original, unit)
    counts = collections.Counter()
    for malformed in (None, [], {"structured": True, "code_objects": []},
                      {"structured": 5, "code_objects": [None] * len(unit["code_objects"])},
                      dict(unit, structured=4), dict(unit, complete=True)):
        try:
            oracle.comparison_outcomes(original, malformed)
        except oracle.InvalidCode:
            counts["malformed_reports_refused"] += 1
        else:
            raise AssertionError("malformed partial report accepted")
    def compare(text):
        return oracle.compare_objects(original, compile(text, "partial-candidate", "exec", dont_inherit=True), outcomes)
    result = compare(STUB)
    assert result["status"] == "incomplete", result
    assert sum(row["status"] == "verified" for row in result["code_objects"]) == 5, result
    counts["partial_identity"] += 1
    mutations = {
        "module_constant": ("value = 7", "value = 8"),
        "default": ("int = 2", "int = 4"),
        "keyword_default": ('str = "v"', 'str = "changed"'),
        "annotation": ("a: int", "a: str"),
        "return_annotation": ("-> int", "-> str"),
        "decorator": ("@decorate", "@other"),
        "sibling": ("x + 9", "x - 9"),
        "nested_default": ("inner(x=3)", "inner(x=4)"),
        "closure": ("            token", "            missing"),
        "base": ("Unknown(Base", "Unknown(Other"),
        "metaclass": ("metaclass=Meta", "metaclass=Other"),
        "parameter": ("unavailable(a:", "unavailable(b:"),
        "parameter_kind": ("2, /, *", "2, *"),
        "signature_flags": ("inner(x=3)", "inner(x=3, *args)"),
        "structured_method": ("return self.visible", "return self.__private"),
    }
    for name, (before, after) in mutations.items():
        result = compare(STUB.replace(before, after))
        assert result["status"] == "mismatch", (name, result)
        assert not any(row["status"] == "verified" for row in result["code_objects"]), name
        counts["mutations_detected"] += 1
    result = compare(STUB.replace("    ...", "    opaque_body_changed = 123", 1))
    assert result["status"] == "incomplete", result
    counts["opaque_body_ignored"] += 1
    if sys.version_info[:2] == (3, 13):
        result = compare(STUB.replace("self.extra = None", "self.changed = None"))
        assert result["status"] == "mismatch", result
        counts["static_attribute_mutation"] += 1
    # A structured child of an opaque parent is verified as a detached
    # definition, never assumed. A matching child is credited; a child whose
    # printed definition does not match is refused and revokes credit.
    hidden = dict(outcomes)
    hidden["<module>"] = "fallback"
    result = oracle.compare_objects(original, original, hidden)
    assert result["status"] == "incomplete", result
    assert any(row["status"] == "verified" for row in result["code_objects"]), result
    counts["detached_child_verified"] += 1
    wrong = compile(SOURCE.replace("return x + 9", "return x - 9"), "partial-candidate", "exec", dont_inherit=True)
    result = oracle.compare_objects(original, wrong, hidden)
    assert result["status"] == "mismatch", result
    assert not any(row["status"] == "verified" for row in result["code_objects"]), result
    counts["detached_child_refused"] += 1
    if args.driver:
        pyc, output = args.work / "partial.pyc", args.work / "partial.py"
        write_pyc(pyc, original)
        process = subprocess.run([str(args.driver), str(pyc), str(output)], capture_output=True, text=True, timeout=30)
        assert process.returncode == 2, process.stderr
        native = json.loads(process.stdout)
        # The ordinary method cleanup now recovers on 3.10/3.11/3.13;
        # the five-body synthetic comparator/mutation contract above stays exact.
        expected_native = 5 if sys.version_info[:2] == (3, 12) else 6
        assert native["structured"] == expected_native and native["fallback"] == 10 - expected_native and native["failed"] == 0, native
        assert native["code_objects"][7]["outcome"] == ("fallback" if expected_native == 5 else "structured"), native
        result = oracle.compare_paths(pyc, output, unit=native)
        assert result["status"] == "incomplete", result
        assert sum(row["status"] == "verified" for row in result["code_objects"]) == expected_native, result
        (args.work / "unit.json").write_text(json.dumps(native, indent=2) + "\n", encoding="utf-8")
        counts["native_partial"] += 1
    (args.work / "results.json").write_text(json.dumps({"interpreter": oracle.fingerprint(), "counts": counts}, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(dict(counts), sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
