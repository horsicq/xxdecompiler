# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K96: real compiled 3.6-3.9 code with exception entries: module and class
bodies that end in an infinite loop, empty if arms in handlers and with or
finally suites, for loops over try/except whose handler continues and whose
normal path returns, 3.8/3.9 returns inside for loops, and plain if/while
statements in functions that also hold a try/except.
Every input is Python source compiled by the running interpreter; nothing is
executed or imported, no bytecode is edited.

For every fixture and release: no object is structured without strict
verification (no accepted mismatch), the printed source equals the
snapshot, and every object keeps its pinned outcome (k96/expected/pyXY/
cases.json). VERIFY names the objects each K96 proof recovers; REFUSE names
the near-miss sources (one fact differs) that must stay refused with the
given reason."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

ALL = ('py36', 'py37', 'py38', 'py39')
FOR = ('first_open', 'first_open_none', 'first_value', 'early_exit', 'two_handlers', 'bare_handler', 'tested_return')
VERIFY = {}
for _tag in ALL:
    # py_k96_empty_arm: pass arms in handlers, with and finally suites.
    VERIFY[('empty_arms', _tag)] = ('keep_missing', 'keep_any', 'guarded', 'finally_arm', 'handler_value') \
        + (('close_after',) if _tag != 'py39' else ())
    # py_k96_for_terminal / py_k96_handler_continue / py_k96_for_return.
    VERIFY[('protected_for', _tag)] = FOR
    # py_k96_plain_join / py_k96_local_join.
    VERIFY[('plain_join', _tag)] = ('walk', 'walk_short', 'pick', 'scan', 'days')
# py_k96_body_exit: a module or class body ending in an infinite loop.
for _tag in ALL:
    VERIFY[('module_loop', _tag)] = ('Spinner', 'wait_forever') + (('<module>',) if _tag in ('py36', 'py37') else ())
REFUSE = {}
for _tag in ('py36', 'py37'):
    REFUSE[('protected_for', _tag)] = {'with_else': 'exception-protected', 'with_finally': 'exception-protected',
                                       'break_handler': 'interleaving', 'named_handler': 'CONTINUE_LOOP'}
for _tag in ('py38', 'py39'):
    # A with block or a handler return in front of the rotation keeps K42's refusal.
    REFUSE[('protected_for', _tag)] = {'with_else': 'exception-protected', 'break_handler': 'exception-protected',
                                       'with_block': 'stack/creation-site'}


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    pins_path = HERE / 'k96/expected' / tag / 'cases.json'
    pins = {} if a.update_snapshots or not pins_path.exists() else json.loads(pins_path.read_text(encoding='utf-8'))
    found = {}
    for source in sorted((HERE / 'k96/sources').glob('*.py')):
        code = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        pyc, output = a.work / (source.stem + '.pyc'), a.work / (source.stem + '.py')
        support.write_pyc(pyc, code)
        unit = support.run(a.driver, pyc, output)
        verdict = support.verdict(code, unit, output)
        assert verdict['status'] in ('verified', 'incomplete'), (source.stem, verdict['status'])
        rows = {}
        for u, o in zip(unit['code_objects'], verdict['code_objects']):
            # No accepted mismatch: a structured object is a verified object.
            assert (u['outcome'] == 'structured') == (o['status'] == 'verified'), (source.stem, u, o)
            rows[u['qualified_name']] = [u['outcome'], o['status'], u.get('reason') or '']
        found[source.stem] = rows
        last = lambda name: next(v for k, v in rows.items() if k.split('.')[-1] == name)
        for name in VERIFY.get((source.stem, tag), ()):
            assert last(name)[1] == 'verified', (source.stem, name, last(name))
        for name, reason in REFUSE.get((source.stem, tag), {}).items():
            assert last(name)[0] == 'fallback' and reason in last(name)[2], (source.stem, name, last(name))
        snapshot = HERE / 'k96/expected' / tag / source.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), str(snapshot)
        if not a.update_snapshots:
            assert pins.get(source.stem) == rows, (source.stem, pins.get(source.stem), rows)
    if a.update_snapshots:
        pins_path.write_text(json.dumps(found, indent=1, sort_keys=True) + '\n', encoding='utf-8')
    print(json.dumps(dict(release=tag, fixtures=len(found),
                          verified=sum(r[1] == 'verified' for f in found.values() for r in f.values()),
                          objects=sum(len(f) for f in found.values()))))


if __name__ == '__main__':
    main()
