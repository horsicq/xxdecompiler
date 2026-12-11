# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K93: real compiled 3.6-3.9 loops whose bodies hold try/except blocks
(tail if tests threaded to the loop header, 3.8/3.9 infinite loops over
protected code, generator loop tails, 3.9 generators with try/except only).
Every input is Python source compiled by the running interpreter; nothing is
executed or imported, no bytecode is edited.

For every fixture and release: no object is structured without strict
verification (no accepted mismatch), the printed source equals the
snapshot, and every object keeps its pinned outcome (k93/expected/pyXY/
cases.json). VERIFY names the objects each K93 proof recovers; REFUSE names
the near-miss sources (one fact differs) that must stay refused with the
given reason."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

VERIFY = {
    # Tail if test threaded to the header (py_k93_latch_target / latch_join).
    ('threaded_latch', 'py38'): ('f1', 'f2', 'f5', 'f8', 'tail_test', 'tail_test_while', 'tail_test_else'),
    ('threaded_latch', 'py39'): ('f1', 'f2', 'f5', 'f8', 'tail_test', 'tail_test_while', 'tail_test_else'),
    # 3.8/3.9 infinite loops over protected code (py_k93_infinite_body, dead latches).
    ('infinite_loops', 'py38'): ('clear', 'clear2', 'q1', 'q2', 'drain', 'drain_return'),
    ('infinite_loops', 'py39'): ('clear', 'clear2', 'q1', 'q2', 'drain', 'drain_return'),
    # Generator loop tails (py_k93_loop_tail); I16 accepted a mismatch for m6/m7 on 3.8.
    ('generator_loops', 'py38'): ('keys', 'gen2', 'mdiff', 'm3', 'm5', 'm6', 'm7'),
    # 3.9 generators whose only protected regions are try/except (py_k93_suspension_except).
    ('generator_loops', 'py39'): ('gen2', 'mdiff', 'm3', 'm5', 'm6', 'm7', 'gen_except_only'),
}
REFUSE = {
    # A tail if arm that opens a with or try/finally block (not an except setup).
    ('threaded_latch', 'py38'): {'tail_with': 'exception-protected', 'tail_finally_arm': 'exception-protected'},
    ('threaded_latch', 'py39'): {'tail_with': 'exception-protected', 'tail_finally_arm': 'exception-protected'},
    # An infinite loop over try/finally; 3.9: an infinite loop over a with block.
    ('infinite_loops', 'py38'): {'drain_finally': 'exception-protected'},
    ('infinite_loops', 'py39'): {'drain_finally': 'exception-protected', 'q0': 'exception-protected'},
    # 3.9 generators that suspend across a finally suite or a with block.
    ('generator_loops', 'py39'): {'gen_finally': 'resume/exit proof', 'gen_with': 'resume/exit proof',
                                  'keys': 'resume/exit proof'},
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    pins_path = HERE / 'k93/expected' / tag / 'cases.json'
    pins = {} if a.update_snapshots or not pins_path.exists() else json.loads(pins_path.read_text(encoding='utf-8'))
    found = {}
    for source in sorted((HERE / 'k93/sources').glob('*.py')):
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
        snapshot = HERE / 'k93/expected' / tag / source.name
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
