# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Mutation and identity tests. Input code is compiled, never executed."""
from __future__ import print_function
import binascii
import contextlib
import dis
import io
import json
import os
import shutil
import struct
import subprocess
import sys
PROCESS_FLAGS = 0x08000000 if os.name == "nt" else 0
import tempfile
import unittest
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import compare_code as oracle


def replace(code, **changes):
    """CodeType.replace equivalent for 2.7 and 3.6/3.7, test data only."""
    if hasattr(code, "replace"):
        return code.replace(**changes)
    fields = ["co_argcount"]
    if not oracle.PY2:
        fields.append("co_kwonlyargcount")
    fields += ["co_nlocals", "co_stacksize", "co_flags", "co_code", "co_consts",
               "co_names", "co_varnames", "co_filename", "co_name", "co_firstlineno",
               "co_lnotab", "co_freevars", "co_cellvars"]
    return types.CodeType(*(changes.get(field, getattr(code, field)) for field in fields))


@contextlib.contextmanager
def temporary_directory():
    folder = tempfile.mkdtemp(dir=WORK)
    try:
        yield folder
    finally:
        base = os.path.normcase(os.path.realpath(WORK)) + os.sep
        resolved = os.path.normcase(os.path.realpath(folder))
        if not resolved.startswith(base):
            raise ValueError("temporary directory escaped its work root")
        shutil.rmtree(folder)


def write(path, data):
    with open(path, "wb") as stream:
        stream.write(data if isinstance(data, bytes) else data.encode("utf-8"))


def pyc_bytes(code):
    header = 8 if oracle.PY2 else 12 if sys.version_info[:2] < (3, 7) else 16
    import marshal
    return oracle.MAGIC_NUMBER + b"\x00" * (header - 4) + marshal.dumps(code)

PAIRS = {
    "default": ("def f(x=1): pass", "def f(x=2): pass"),
    "kwdefault": ("def f(*, x=1): pass", "def f(*, x=2): pass"),
    "docstring": ('def f():\n "one"', 'def f():\n "two"'),
    "bool_int": ("x = True", "x = 1"),
    "signed_zero": ("x = -0.0", "x = 0.0"),
    "complex_zero": ("x = -0j", "x = 0j"),
    "bytes_text": ("x = b''", "x = ''"),
    "tuple_frozenset": ("def f(x): return x in (1, 2)", "def f(x): return x in {1, 2}"),
    "operands": ("def f(a,b): return a-b", "def f(a,b): return b-a"),
    "is_flag": ("def f(a,b): return a is b", "def f(a,b): return a is not b"),
    "contains_flag": ("def f(a,b): return a in b", "def f(a,b): return a not in b"),
    "inplace": ("def f(a,b):\n a += b\n return a", "def f(a,b):\n a = a+b\n return a"),
    "keyword": ("f(left=1)", "f(right=1)"),
    "decorator": ("@left\ndef f(): pass", "@right\ndef f(): pass"),
    "annotation": ("def f(x: left): pass", "def f(x: right): pass"),
    "closure": ("def f(a,b):\n def g(): return a\n return g", "def f(a,b):\n def g(): return b\n return g"),
    "base": ("class C(left): pass", "class C(right): pass"),
    "class_keyword": ("class C(metaclass=left): pass", "class C(metaclass=right): pass"),
    "scope": ("def f():\n global x\n x=1", "def f():\n x=1"),
    "handlers": ("try: f()\nexcept ValueError: a()\nexcept TypeError: b()", "try: f()\nexcept TypeError: b()\nexcept ValueError: a()"),
    "nested_name": ("def f():\n def a(): pass\n return a", "def f():\n def b(): pass\n return b"),
    "generator": ("def f():\n if False: yield 1", "def f():\n if False: return 1"),
    "future": ("from __future__ import annotations\ndef f(x: int): pass", "def f(x: int): pass"),
    "posonly": ("def f(a, /): pass", "def f(a): pass"),
    "kwonly": ("def f(*, a): pass", "def f(a): pass"),
    "varargs": ("def f(*a): pass", "def f(**a): pass"),
    "big_int": ("x=1234567890123456789012345678901234567890", "x=1234567890123456789012345678901234567891"),
    "repeated_lambdas": ("x=(lambda: 1, lambda: 2)", "x=(lambda: 2, lambda: 1)"),
    "async_flag": ("async def f(): return 1", "def f(): return 1"),
    "jump": ("def f(x):\n if x: return 1\n return 2", "def f(x):\n if not x: return 1\n return 2"),
}


if sys.version_info[:2] < (3, 8):
    del PAIRS["posonly"]
if sys.version_info[:2] < (3, 7):
    del PAIRS["future"]
if oracle.PY2:
    for key in ("kwdefault", "annotation", "class_keyword", "kwonly", "async_flag"):
        del PAIRS[key]
    PAIRS["bytes_text"] = ("x = ''", "x = u''")
    PAIRS.update({"int_long": ("x=1", "x=1L"),
                  "dict_order": ("x={key(): value()}", "x={value(): key()}"),
                  "tuple_parameter": ("def f((a,b)): return a", "def f((a,b)): return b"),
                  "future27": ("from __future__ import division\nx=a/b", "x=a/b")})


def compiled(source, optimize=0):
    return oracle.compile_source(source, "<mutation>", optimize=optimize)


class Mutations(unittest.TestCase):
    totals = {"mismatch": 0, "verified": 0}

    @classmethod
    def tearDownClass(cls):
        print("Comparison assertions: " + json.dumps(cls.totals, sort_keys=True))
        sys.stdout.flush()

    if oracle.PY2:
        @contextlib.contextmanager
        def subTest(self, **unused):
            yield

    def check(self, left, right, expected):
        result = oracle.compare_objects(left, right)
        self.assertEqual(result["status"], expected, result)
        self.totals[expected] += 1
        return result

    def test_sources(self):
        for name, (left, right) in PAIRS.items():
            with self.subTest(name=name):
                a, b = compiled(left), compiled(right)
                self.check(a, b, "mismatch")
                self.check(a, compiled(left), "verified")
                self.check(b, compiled(right), "verified")

    def test_fields(self):
        # Locate by type, never by a presumed compiler constant ordering.
        source = "def f(a, /, b=1, *, c=2):\n x=a+b\n return x+c" if sys.version_info[:2] >= (3, 8) else "def f(a,b=1):\n x=a+b\n return x"
        if not oracle.PY2 and sys.version_info[:2] < (3, 8):
            source = "def f(a,b=1,*,c=2):\n x=a+b\n return x+c"
        code = next(x for x in compiled(source).co_consts
                    if hasattr(x, "co_code"))
        changes = {"co_argcount": 1, "co_posonlyargcount": 0, "co_kwonlyargcount": 0,
                   "co_flags": code.co_flags ^ 32, "co_name": "renamed",
                   "co_varnames": tuple("v" + str(i) for i in range(code.co_nlocals)),
                   "co_cellvars": ("cell",), "co_freevars": ("free",),
                   "co_names": ("global",), "co_stacksize": code.co_stacksize + 1,
                   "co_nlocals": code.co_nlocals + 1}
        if hasattr(code, "co_qualname"):
            changes["co_qualname"] = "outer.<locals>.renamed"
        changes = {field: value for field, value in changes.items() if hasattr(code, field)}
        for field, value in changes.items():
            with self.subTest(field=field):
                args = {field: value}
                if field == "co_nlocals":
                    args["co_varnames"] = code.co_varnames + ("extra",)
                self.check(code, replace(code, **args), "mismatch")
        self.check(code, replace(code, co_filename="elsewhere", co_firstlineno=99), "verified")
        table = "co_linetable" if hasattr(code, "co_linetable") else "co_lnotab"
        if sys.version_info[:2] == (3, 14):
            # K28 requires complete position coverage even though source
            # coordinates themselves are ignored by the strict comparison.
            with self.assertRaises(oracle.InvalidCode):
                oracle.compare_objects(code, replace(code, **{table: b""}))
            shifted = next(x for x in compiled("\n" + source).co_consts
                           if hasattr(x, "co_code"))
            self.check(code, replace(code, **{table: getattr(shifted, table)}), "verified")
        else:
            self.check(code, replace(code, **{table: b""}), "verified")

    def test_constants(self):
        code = compiled("pass")
        nan = struct.unpack("!d", binascii.unhexlify("7ff8000000000042"))[0]
        other_nan = struct.unpack("!d", binascii.unhexlify("7ff8000000000043"))[0]
        equal = [nan, complex(nan, -0.0), (True, b"", (1,)), frozenset((nan, 4)),
                 10**200, Ellipsis, slice(1, 2, -1), frozenset((10**5000,)),
                 frozenset((compiled("x=1"), compiled("x=2"))), (compiled("x=1"),)]
        for value in equal:
            with self.subTest(kind=type(value).__name__):
                self.check(replace(code, co_consts=(None, value)), replace(code, co_consts=(None, value)), "verified")
        for left, right in [(True, 1), (-0.0, 0.0), (nan, other_nan), (b"", u""),
                            ((1,), frozenset((1,))), ((True,), (1,)),
                            (frozenset((True,)), frozenset((1,))),
                            (frozenset((-0.0,)), frozenset((0.0,))),
                            (slice(1, 2, 3), slice(1, 2, 4)),
                            (complex(nan, -0.0), complex(nan, 0.0))]:
            self.check(replace(code, co_consts=(None, left)), replace(code, co_consts=(None, right)), "mismatch")
        self.check(code, replace(code, co_consts=code.co_consts + (123,)), "mismatch")
        same_nan = struct.unpack("!d", binascii.unhexlify("7ff8000000000042"))[0]
        self.check(replace(code, co_consts=(nan,)), replace(code, co_consts=(same_nan,)), "verified")
        self.check(replace(code, co_consts=(frozenset((compiled("x=1"),)),)),
                   replace(code, co_consts=(frozenset((compiled("x=2"),)),)), "mismatch")
        if oracle.PY2:
            for left, right in ((1, long(1)), (frozenset((1,)), frozenset((long(1),))),
                                ("x", u"x"), (frozenset(("x",)), frozenset((u"x",)))):
                self.check(replace(code, co_consts=(left,)), replace(code, co_consts=(right,)), "mismatch")

    def test_optimization(self):
        if oracle.PY2:
            with self.assertRaises(oracle.InvalidCode):
                compiled("assert condition", 1)
            return
        for text in ("assert condition", '"module doc"\ndef f():\n "function doc"\n pass'):
            a, b = compiled(text, 0), compiled(text, 2)
            self.check(a, b, "mismatch")
            self.check(b, compiled(text, 2), "verified")

    def test_instructions_and_exceptions(self):
        # Force EXTENDED_ARG and exercise canonical jump boundaries.
        source = "\n".join("v%d=%d" % (i, i) for i in range(300)) + "\nif v0:\n v1=0"
        code = compiled(source)
        self.check(code, compiled("\n\n" + source), "verified")
        code = compiled("try: f()\nexcept Exception: pass")
        if hasattr(code, "co_exceptiontable"):
            table = bytearray(code.co_exceptiontable)
            table[3] ^= 1  # lasti only
            self.check(code, replace(code, co_exceptiontable=bytes(table)), "mismatch")
            table[3] ^= 3  # depth
            self.check(code, replace(code, co_exceptiontable=bytes(table)), "mismatch")
            with self.assertRaises(oracle.InvalidCode):
                oracle.compare_objects(code, replace(code, co_exceptiontable=b"\x80"))

    def test_fixture_oracles(self):
        root = os.path.join(HERE, "py27" if oracle.PY2 else "fixtures")
        release = "py%d%d" % sys.version_info[:2]
        base = os.path.join(root, "compiled", release)
        for directory, _, files in os.walk(base):
            for name in sorted(files):
                if not name.endswith(".pyc"):
                    continue
                pyc = os.path.join(directory, name)
                source = os.path.join(root, "src", os.path.relpath(pyc, base)[:-1])
                with self.subTest(fixture=source):
                    result = oracle.compare_paths(pyc, source)
                    self.assertEqual(result["status"], "verified", result)
                    self.totals["verified"] += 1

    def test_limits(self):
        with self.assertRaises(oracle.InvalidCode):
            oracle.constant_key((1,), budget=[0])
        with self.assertRaises(oracle.InvalidCode):
            oracle.Comparator().constant(None, None, "constant", oracle.MAX_DEPTH + 1)

    def test_class_first_line(self):
        if sys.version_info[:2] != (3, 13):
            return
        for source in ("class C:\n value=7\n", "@decorate\nclass C:\n value=7\n"):
            original = compiled(source)
            self.check(original, compiled("\n\n\n" + source), "verified")
            child = next(item for item in original.co_consts if type(item) is types.CodeType)
            values = list(child.co_consts)
            index = next(item.arg for item in dis.get_instructions(child)
                         if item.opname == "LOAD_CONST" and type(item.argval) is int and item.argval == child.co_firstlineno)
            values[index] += 123
            changed = replace(child, co_consts=tuple(values))
            constants = tuple(changed if item is child else item for item in original.co_consts)
            self.check(original, replace(original, co_consts=constants), "mismatch")
        self.check(compiled("class C:\n __firstlineno__=99\n"), compiled("class C:\n __firstlineno__=98\n"), "mismatch")

    def test_superinstruction_origins(self):
        one_line = "def f(call,a,b,c):\n return call(a,b,c)\n"
        several_lines = "def f(call,a,b,c):\n return call(\n a,\n b,\n c)\n"
        self.check(compiled(one_line), compiled(several_lines), "verified")
        self.check(compiled(one_line), compiled(several_lines.replace(" b,", " c,")), "mismatch")

    def test_cli_inputs(self):
        with temporary_directory() as folder:
            pyc, src = os.path.join(folder, "x.pyc"), os.path.join(folder, "x.py")
            write(src, b"x=1\n")
            write(pyc, pyc_bytes(compiled("x=1")))
            self.assertEqual(oracle.compare_paths(pyc, src)["status"], "verified")
            command = [sys.executable] + (["-E", "-s", "-B"] if oracle.PY2 else ["-I", "-B"]) + [os.path.abspath(oracle.__file__),
                       "--original", pyc, "--source", src, "--json"]
            process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=PROCESS_FLAGS)
            output, error = process.communicate()
            self.assertEqual(process.returncode, 0)
            self.assertEqual(json.loads(output)["status"], "verified", error)
            # json.loads yields unicode outcomes on 2.7. Exercise both the
            # public CLI and the exact native report validation path.
            report = os.path.join(folder, "unit.json")
            unit = {"structured": 1, "complete": True, "code_objects": [{"outcome": "structured"}]}
            write(report, json.dumps(unit))
            process = subprocess.Popen(command + ["--unit-report", report], stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=PROCESS_FLAGS)
            output, error = process.communicate()
            self.assertEqual(process.returncode, 0, error)
            self.assertEqual(json.loads(output)["status"], "verified")
            for bad in (dict(unit, structured=True), dict(unit, structured=0), dict(unit, complete=False),
                        dict(unit, code_objects=[{"outcome": 1}])):
                with self.assertRaises(oracle.InvalidCode):
                    oracle.comparison_outcomes(compiled("x=1"), bad)
            self.assertEqual(oracle.compare_paths(pyc, src, flags=1024)["status"], "invalid_input")
            if not oracle.PY2:
                write(src, b"assert value\n")
                write(pyc, pyc_bytes(compiled("assert value", 1)))
                self.assertEqual(oracle.compare_paths(pyc, src, optimize=1)["status"], "verified")
                self.assertEqual(oracle.compare_paths(pyc, src, optimize=0)["status"], "mismatch")
            else:
                self.assertEqual(oracle.compare_paths(pyc, src, optimize=1)["status"], "invalid_input")
                # The child compiles our original probe only, never runs it.
                for level in (1, 2):
                    probe = "import marshal,imp; f=open(%r,'wb'); f.write(imp.get_magic()+'\\0'*4+marshal.dumps(compile('assert value','<probe>','exec',0,True))); f.close()" % pyc
                    subprocess.check_call([sys.executable, "-E", "-s", "-B", "-O" if level == 1 else "-OO", "-c", probe], creationflags=PROCESS_FLAGS)
                    write(src, b"assert value\n")
                    process = subprocess.Popen(command[:1] + ["-O" if level == 1 else "-OO"] + command[1:] + ["--optimize", str(level)],
                                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=PROCESS_FLAGS)
                    output, error = process.communicate()
                    self.assertEqual(process.returncode, 0, error)
                    self.assertEqual(json.loads(output)["status"], "verified")
            write(src, b"this is (")
            self.assertEqual(oracle.compare_paths(pyc, src)["status"], "does_not_compile")
            valid = pyc_bytes(compiled("pass"))
            for data in (b"", b"bad!" + b"\x00" * 20, valid + b"junk",
                         valid[:8 if oracle.PY2 else 12 if sys.version_info[:2] < (3, 7) else 16] + b"0"):
                write(pyc, data)
                self.assertEqual(oracle.compare_paths(pyc, src)["status"], "invalid_input")

    def test_py27_boundaries(self):
        if not oracle.PY2:
            return
        code = compiled("x=1")
        def op(name, arg=None):
            return chr(dis.opmap[name]) + (struct.pack("<H", arg) if arg is not None else b"")
        # Both odd byte lengths and odd jump destinations are legal in 2.7.
        data = op("JUMP_ABSOLUTE", 3) + op("LOAD_CONST", 0) + op("RETURN_VALUE")
        shape, exceptions = oracle.canonical(replace(code, co_code=data))
        self.assertEqual(shape[0], ("JUMP_ABSOLUTE", 1))
        self.assertEqual(exceptions, [])
        large = replace(code, co_consts=(None,) * 65537,
                        co_code=op("EXTENDED_ARG", 1) + op("LOAD_CONST", 0) + op("RETURN_VALUE"))
        self.assertEqual(oracle.canonical(large)[0][0], ("LOAD_CONST", 65536))
        saved = oracle.MAX_NODES
        try:
            oracle.MAX_NODES = 5
            with self.assertRaises(oracle.InvalidCode):
                oracle.canonical(replace(code, co_consts=(None,) * 10, co_code=op("LOAD_CONST", 0) + op("RETURN_VALUE")))
        finally:
            oracle.MAX_NODES = saved
        with self.assertRaises(oracle.InvalidCode):
            oracle.canonical(replace(large, co_code=op("JUMP_ABSOLUTE", 6) + op("EXTENDED_ARG", 1)
                                     + op("LOAD_CONST", 0) + op("RETURN_VALUE")))
        mapping = next(x for x in compiled("def mapping(): return {key(): value()}").co_consts
                       if type(x) is types.CodeType)
        calls = [item for item in oracle.py27_instructions(mapping.co_code) if item.opname == "LOAD_GLOBAL"]
        self.assertEqual([mapping.co_names[item.arg] for item in calls], ["value", "key"])
        changed = bytearray(mapping.co_code)
        for item, replacement in zip(calls, reversed(calls)):
            changed[item.offset + 1:item.offset + 3] = bytearray(struct.pack("<H", replacement.arg))
        self.check(mapping, replace(mapping, co_code=str(changed)), "mismatch")
        for invalid in (op("JUMP_ABSOLUTE", 4) + data[3:], op("JUMP_ABSOLUTE", len(data)) + data[3:],
                        op("LOAD_CONST"), op("LOAD_CONST") + b"\x00", chr(255),
                        op("LOAD_CONST", 65000), op("EXTENDED_ARG", 1),
                        op("EXTENDED_ARG", 1) + op("RETURN_VALUE"),
                        op("EXTENDED_ARG", 1) + op("EXTENDED_ARG", 1) + op("LOAD_CONST", 0)):
            with self.assertRaises(oracle.InvalidCode):
                oracle.canonical(replace(code, co_code=invalid))
        child = next(x for x in compiled("def f(a): return a").co_consts if type(x) is types.CodeType)
        other = next(x for x in compiled("def f(b): return b").co_consts if type(x) is types.CodeType)
        opaque = {"<module>": "fallback"}
        self.assertEqual(oracle.compare_objects(child, child, opaque)["status"], "incomplete")
        self.assertEqual(oracle.compare_objects(child, other, opaque)["status"], "mismatch")
        self.check(child, replace(child, co_lnotab=b"\xff\xff"), "verified")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--work-dir", default=os.path.join(HERE, ".work"))
    args, remaining = parser.parse_known_args()
    WORK = args.work_dir
    if not os.path.isdir(WORK):
        os.makedirs(WORK)
    print(json.dumps({"interpreter": oracle.fingerprint(), "source_mutations": len(PAIRS)}))
    sys.stdout.flush()
    unittest.main(argv=[sys.argv[0]] + remaining)
