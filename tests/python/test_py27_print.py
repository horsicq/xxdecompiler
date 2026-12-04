# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only tests of the C 2.7 printer, independent of bytecode recovery."""
from __future__ import print_function
import argparse
import json
import os
import subprocess
import sys
PROCESS_FLAGS = 0x08000000 if os.name == "nt" else 0

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare_code as oracle
from test_compare_code import replace, pyc_bytes

REFERENCE = '''def printing(a,b,f):
 print
 print a,b
 print a,b,
 print >>f
 print >>f,a,b
 print >>f,a,b,
def executing(s,g,l):
 exec s
 exec s in g
 exec s in g,l
def representation(a):
 return `a`
def raising0(E,v,tb):
 raise
def raising1(E,v,tb):
 raise E
def raising2(E,v,tb):
 raise E,v
def raising3(E,v,tb):
 raise E,v,tb
def handling():
 try:
  work()
 except E,e:
  pass
def parameters(a,(b,(c,d))):
 return a,b,c,d
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", required=True)
    parser.add_argument("--work", required=True)
    args = parser.parse_args()
    if not oracle.PY2:
        parser.error("requires CPython 2.7")
    if not os.path.isdir(args.work):
        os.makedirs(args.work)
    subprocess.check_call([args.driver, "--unit"], creationflags=PROCESS_FLAGS)
    emitted = subprocess.check_output([args.driver, "--statements"], creationflags=PROCESS_FLAGS)
    with open(os.path.join(args.work, "statements.py"), "wb") as stream:
        stream.write(emitted)
    result = oracle.compare_objects(oracle.compile_source(REFERENCE, "<reference>"),
                                    oracle.compile_source(emitted, "<printed>"))
    assert result["status"] == "verified", result
    future = subprocess.check_output([args.driver, "--futures"], creationflags=PROCESS_FLAGS)
    assert oracle.compile_source(future, "<future>").co_flags & 0x3e000 == 0x3e000
    values = [0, 1, -2147483648, 2147483647, long(0), long(1), long(-2147483649),
              -(long(1) << 100), long(1) << 200, "", "ascii", "\x00\x80\xff'\\\n",
              u"", u"text \u00e9 \u20ac \U00010000", u"\ud800", (1, long(1), "x", u"x"),
              1.25, -0.0, None, long(1) << (65535 * 15)]
    count = 0
    for flags in (0, 0x20000):
        for index, value in enumerate(values):
            pyc = os.path.join(args.work, "literal-%d-%d.pyc" % (flags, index))
            code = replace(oracle.compile_source("value=None", "<literal>"), co_consts=(value,))
            with open(pyc, "wb") as stream:
                stream.write(pyc_bytes(code))
            text = subprocess.check_output([args.driver, "--literal", pyc, str(flags)], creationflags=PROCESS_FLAGS)
            candidate = oracle.compile_source(text, "<printed-literal>", mode="eval", flags=flags)
            instructions = oracle.canonical(candidate)[0]
            assert instructions[-2][0] == "LOAD_CONST", instructions
            actual = candidate.co_consts[instructions[-2][1]]
            reason = oracle.Comparator().constant(value, actual, "literal", 0)
            assert reason is None, (index, flags, repr(text), reason)
            count += 1
    # True/False are ordinary name loads in 2.7, not bool literals. A bool
    # marshal constant cannot be silently emitted as a shadowable name.
    refused = [True, False, Ellipsis, float("nan"), float("inf"), [], {}, long(1) << (65536 * 15)]
    for index, value in enumerate(refused):
        pyc = os.path.join(args.work, "refused-%d.pyc" % index)
        with open(pyc, "wb") as stream:
            stream.write(pyc_bytes(replace(oracle.compile_source("value=None", "<refused>"), co_consts=(value,))))
        process = subprocess.Popen([args.driver, "--literal", pyc, "0"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=PROCESS_FLAGS)
        output, error = process.communicate()
        assert process.returncode == 1 and not output, (index, process.returncode, output[:100], error)
    print(json.dumps({"literal_type_and_bit_checks": count, "statement_objects": len(result["code_objects"]),
                      "statement_status": result["status"], "literal_refusals": len(refused),
                      "future_flags": "0x3e000", "interpreter": oracle.fingerprint()}, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
