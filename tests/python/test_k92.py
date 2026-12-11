# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K92: real compiled 3.6-3.9 shapes (named-handler binding restore on 3.9,
3.8 return inside with blocks, 3.9 threaded try exits, 3.9 finally suites
with branches). Every input is Python source compiled by the running
interpreter; nothing is executed or imported, no bytecode is edited.

For every fixture and release: no object is structured without strict
verification (no accepted mismatch), the printed source equals the
snapshot, and every object keeps its pinned outcome (k92/expected/pyXY/
cases.json). VERIFY names the objects each K92 proof recovers; REFUSE names
the near-miss sources (one fact differs) that must stay refused with the
given reason."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

VERIFY = {
    ('named_handlers', 'py39'): ('a', 'b', 'c', 'd', 'e', 'n_f2', 'n_f3', 'n_f5', 'n_f6', 'n_f7', 'inner'),
    ('with_returns', 'py38'): ('f', 'w_a', 'w_b', 'v_h'),
    ('finally_branches', 'py39'): ('fb_a', 'fb_d'),
    ('finally_returns', 'py38'): ('a', 'b', 'c', 'two', 'gen'),
    ('protected_arms', 'py39'): ('fileno', 'raises', 'elif_arm', 'handler_completes', 'finally_arm'),
    ('handler_returns', 'py38'): ('f', 'f2', 'two_returns', 'typed_then_named', 'global_name', 'closure_name'),
    ('threaded_exits', 'py39'): ('close', 'close2', 'close3', 'do_add', 'do_add2', 't_a', 't_c', 't_e'),
}
REFUSE = {
    # A threaded else exit of the last named handler is not a `continue`.
    ('named_else_latch', 'py39'): {'foo': 'threaded else exit', 'foo2': 'threaded else exit', 'foo3': 'threaded else exit'},
    # A named handler in front of an unnamed one, inside a loop, with an else suite.
    ('named_handlers', 'py39'): {'n_f1': 'threaded else exit'},
    # Chains with a try, a finally or a loop exit between the return and the with.
    ('with_returns', 'py38'): {'v_k': 'legacy shared cleanup', 'v_m': 'legacy shared cleanup', 'v_q': 'legacy shared cleanup'},
    # A handler that returns has no threaded exit jump.
    ('threaded_exits', 'py39'): {'t_b': 'not JUMP_FORWARD'},
    # A finally suite that returns, loops or is followed by a handler region.
    ('finally_branches', 'py39'): {'fb_b': 'P8', 'fb_f': 'P8', 'fb_g2': 'P8'},
    # A finally return that also leaves a loop, a with, an outer try or a handler.
    ('finally_returns', 'py38'): {'handled': 'legacy shared cleanup', 'nested': 'legacy shared cleanup',
                                  'in_loop': 'legacy shared cleanup', 'in_with': 'legacy shared cleanup'},
    # 3.9: a body that ends in an explicit `return None` before its finally copy.
    ('finally_returns', 'py39'): {'two': 'explicit return None'},
    # A handler return that also leaves a loop, a with or an outer try.
    ('handler_returns', 'py38'): {'in_loop': 'legacy shared cleanup', 'in_with': 'legacy shared cleanup',
                                  'in_try': 'legacy shared cleanup', 'in_finally_try': 'legacy shared cleanup'},
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    pins_path = HERE / 'k92/expected' / tag / 'cases.json'
    pins = {} if a.update_snapshots or not pins_path.exists() else json.loads(pins_path.read_text(encoding='utf-8'))
    found = {}
    for source in sorted((HERE / 'k92/sources').glob('*.py')):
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
        snapshot = HERE / 'k92/expected' / tag / source.name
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
