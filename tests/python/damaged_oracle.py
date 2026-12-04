# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only oracle worker for damaged_run.py (CPython 3.6-3.13, run with -I -B).

Reads one JSON request per line: {"pyc": path, "source": path, "unit": report or null}.
Answers one JSON line: whether the emitted source compiles with this interpreter, and,
when the report claims structured objects, the strict comparator's verdict for them
against the (possibly damaged) pyc. The pyc is only parsed with marshal by the
comparator; the source is only compiled. Nothing is executed or imported.

The syntax of this file must stay valid for CPython 3.6.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare_code as oracle  # noqa: E402  (our own adjacent helper)


def answer(request):
    reply = dict(compiles=None, compile_error=None, status=None, reason=None, structured=[], verified=[])
    with open(request['source'], 'rb') as stream:
        data = stream.read(oracle.MAX_BYTES + 1)
    try:
        compile(data, '<damaged>', 'exec', dont_inherit=True)
        reply['compiles'] = True
    except (SyntaxError, ValueError, TypeError, OverflowError, MemoryError, RecursionError, SystemError) as exc:
        reply['compiles'] = False
        reply['compile_error'] = '%s: %s' % (type(exc).__name__, str(exc)[:300])
    unit = request.get('unit')
    if not unit or not unit.get('structured'):
        return reply
    flags = 0
    code = None
    pyc = request['pyc']
    with open(pyc, 'rb') as stream:
        head = stream.read(8)
    if sys.version_info[:2] >= (3, 7) and len(head) == 8 and head[4:8] == bytes((2, 0, 0, 0)):
        # CPython's import accepts flags 2 (unchecked-source bit without the
        # hash bit, a timestamp pyc); compare_code only admits 0, 1 and 3.
        with open(pyc, 'rb') as stream:
            data = stream.read()
        pyc = pyc + '.flags0.pyc'
        with open(pyc, 'wb') as stream:
            stream.write(data[:4] + bytes(4) + data[8:])
        reply['header_flags'] = 2
    try:
        code = oracle.load_pyc(pyc)
        flags = code.co_flags & 0x1fe0000
    except Exception as exc:  # any load failure: the comparator reports invalid_input
        reply['load_error'] = '%s: %s' % (type(exc).__name__, str(exc)[:300])
    result = oracle.compare_paths(pyc, request['source'], flags=flags, unit=unit)
    reply['status'] = result.get('status')
    reply['reason'] = (result.get('reason') or '')[:500] if result.get('reason') else None
    if code is not None:
        try:
            outcomes = oracle.comparison_outcomes(code, unit)
            reply['structured'] = sorted(path for path, value in outcomes.items() if value == 'structured')
        except Exception as exc:
            reply['outcome_error'] = '%s: %s' % (type(exc).__name__, str(exc)[:300])
    reply['verified'] = sorted(row['path'] for row in result.get('code_objects', []) if row.get('status') == 'verified')
    return reply


def main():
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            reply = answer(json.loads(line))
        except Exception as exc:
            reply = dict(error='%s: %s' % (type(exc).__name__, str(exc)[:300]))
        sys.stdout.write(json.dumps(reply) + '\n')
        sys.stdout.flush()
    return 0


if __name__ == '__main__':
    sys.exit(main())
