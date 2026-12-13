# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K99: real compiled 3.6-3.9 code: returned Boolean/conditional values whose
join jump the peephole pass replaced by a RETURN_VALUE copy (chained
comparisons included), `if not a and b:` with an else suite on 3.7-3.9, and
3.7-3.9 chained comparisons in conditions whose exits were threaded through
the enclosing arm's exit jump or through a following `continue` jump.
Every input is Python source compiled by the running interpreter; nothing is
executed or imported, no bytecode is edited.

For every fixture and release: no object is structured without strict
verification (no accepted mismatch), the printed source equals the
snapshot, and every object keeps its pinned outcome (k99/expected/pyXY/
cases.json). VERIFY names the objects each K99 proof recovers; REFUSE names
the near-miss sources that must stay refused with the given reason."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

ALL = ('py36', 'py37', 'py38', 'py39')
LATER = ('py37', 'py38', 'py39')
VERIFY = {}
REFUSE = {}
for _tag in ALL:
    # py_k99_values_supported / py_k99_values_chain (values.c).
    VERIFY[('value_tails', _tag)] = ('smaller', 'hex_digit', 'in_window', 'pick', 'middle_chain', 'stored')
for _tag in LATER:
    # py_k99_negated_and / py_k99_identity (k48.c).
    VERIFY[('negated_and', _tag)] = ('round_sign', 'mode', 'not_identity', 'not_member', 'three_terms', 'grouped', 'in_loop')
    # py_k99_chain_thread / py_k99_chain_cleanup / py_k99_chain_skip.
    VERIFY[('threaded_chains', _tag)] = ('classify', 'bucket', 'check_range', 'last_good')
    REFUSE[('negated_and', _tag)] = {'retry_loop': 'backward conditional edge'}
    # A negated chain in front of a return in an infinite loop, a negated
    # and-group whose last term is an identity test, and a chain as the last
    # term of an `or` stay refused.
    REFUSE[('threaded_chains', _tag)] = {'draw': 'backward jump/continue target',
                                         'compound': 'conditional value/stack merge',
                                         'either': 'conditional value/stack merge'}
REFUSE[('negated_and', 'py36')] = {'retry_loop': 'backward conditional edge', 'grouped': 'conditional value/stack merge'}
REFUSE[('threaded_chains', 'py36')] = {'draw': 'backward jump/continue target'}


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    pins_path = HERE / 'k99/expected' / tag / 'cases.json'
    pins = {} if a.update_snapshots or not pins_path.exists() else json.loads(pins_path.read_text(encoding='utf-8'))
    found = {}
    for source in sorted((HERE / 'k99/sources').glob('*.py')):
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
        snapshot = HERE / 'k99/expected' / tag / source.name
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
