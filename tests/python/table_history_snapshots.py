# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Select additive table-history snapshots, or generate strict preservation proofs."""
import argparse
import concurrent.futures
import hashlib
import functools
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
from protected_snapshots import snapshot_path as protected_snapshot

HERE = Path(__file__).resolve().parent

def digest(data):
    return hashlib.sha256(data).hexdigest()

@functools.lru_cache(maxsize=1)
def entries():
    result = {}
    for path in sorted((HERE/'table_history').glob('compat-py*.json')):
        result.update(json.loads(path.read_text(encoding='utf-8'))['entries'])
    return result

def snapshot_path(original):
    entry = entries().get(original.relative_to(HERE).as_posix())
    if entry is None:
        return protected_snapshot(original)
    replacement = HERE/'table_history'/entry['replacement']
    assert digest(original.read_bytes()) == entry['original_sha256'], original
    assert digest(replacement.read_bytes()) == entry['replacement_sha256'], replacement
    return replacement

def recovered(original):
    entry = entries().get(original.relative_to(HERE).as_posix())
    return entry is not None and entry['after_status'] == 'verified'

def native(driver, pyc, output):
    proc = subprocess.run([str(driver.resolve()), str(pyc), str(output)], capture_output=True, timeout=30)
    assert proc.returncode in (0, 2), (pyc, proc.returncode, proc.stderr)
    return json.loads(proc.stdout)

def generate(args):
    sys.path.insert(0, str(HERE))
    import compare_code as oracle
    tag = 'py%d%d' % sys.version_info[:2]
    args.work.mkdir(parents=True, exist_ok=True)
    previous_compat = json.loads((HERE/'remnants/compat.json').read_text(encoding='utf-8'))
    cases = []
    for family in ('fixtures', 'compose', 'remnants', 'bindings', 'branches', 'pending', 'tail', 'star', 'merged', 'elif', 'corpus_shapes', 'protocols'):
        for original in sorted((HERE/family/'expected'/tag).rglob('*.py')):
            relative = original.relative_to(HERE/family/'expected'/tag)
            if family == 'fixtures':
                input_path = HERE/family/'compiled'/tag/relative.with_suffix('.pyc')
            else:
                input_path = HERE/family/'src'/relative
            if not input_path.exists():
                continue
            prior = previous_compat.get(original.relative_to(HERE).as_posix())
            selected = HERE/'remnants/compat'/prior['snapshot'] if prior else original
            cases.append((family, relative, input_path, selected))

    def run(pair):
        number, (family, relative, input_path, original) = pair
        folder = args.work/('%04d' % number)
        folder.mkdir(parents=True, exist_ok=True)
        row = dict(path=original.relative_to(HERE).as_posix(), family=family, losses=[], gains=[])
        try:
            pyc = folder/'input.pyc'
            if family == 'fixtures':
                pyc.write_bytes(input_path.read_bytes())
            else:
                code = compile(input_path.read_bytes(), family+'/'+relative.as_posix(), 'exec', dont_inherit=True, optimize=0)
                pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
            code = oracle.load_pyc(pyc)
            old_source, new_source = folder/'before.py', folder/'after.py'
            old_unit = native(args.before_driver, pyc, old_source)
            new_unit = native(args.driver, pyc, new_source)
            assert old_source.read_bytes() == original.read_bytes(), ('snapshot is not a full native module', row['path'])
            def compare(source, unit):
                if unit['structured']:
                    return oracle.compare_paths(pyc, source, flags=code.co_flags & 0x1fe0000, unit=unit)
                compile(source.read_bytes(), '<opaque>', 'exec', dont_inherit=True, optimize=0)
                return dict(status='incomplete', code_objects=[])
            before = compare(old_source, old_unit)
            after = compare(new_source, new_unit)
            assert before['status'] in ('verified', 'incomplete'), ('before', before)
            assert after['status'] in ('verified', 'incomplete'), ('after', after)
            assert len(old_unit['code_objects']) == len(new_unit['code_objects'])
            paths = {path: i for i, path in enumerate(oracle.comparison_outcomes(code, new_unit))}
            verified = {paths[o['path']] for o in after['code_objects'] if o['status']=='verified'}
            for i, (a, b) in enumerate(zip(old_unit['code_objects'], new_unit['code_objects'])):
                assert a['qualified_name'] == b['qualified_name']
                if a['outcome']=='structured' and (b['outcome']!='structured' or i not in verified):
                    row['losses'].append(dict(index=i, name=a['qualified_name'], reason=b['reason']))
                if a['outcome']!='structured' and b['outcome']=='structured':
                    row['gains'].append(dict(index=i, name=b['qualified_name']))
            assert not row['losses'], row['losses']
            changed = old_source.read_bytes() != new_source.read_bytes()
            row.update(changed=changed, before_status=before['status'], after_status=after['status'],
                       original_sha256=digest(original.read_bytes()), replacement_sha256=digest(new_source.read_bytes()),
                       input_sha256=digest(pyc.read_bytes()), before_unit=old_unit, after_unit=new_unit,
                       before=before, after=after)
            if changed:
                replacement = Path('compat')/original.relative_to(HERE)
                target = HERE/'table_history'/replacement
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(new_source.read_bytes())
                row['replacement'] = replacement.as_posix()
            (folder/'proof.json').write_text(json.dumps(row, indent=2)+'\n', encoding='utf-8')
        except Exception as exc:
            row['error'] = repr(exc)
        return row

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows = list(pool.map(run, enumerate(cases)))
    errors = [r for r in rows if 'error' in r]
    registry = {}
    for row in rows:
        if row.get('changed') and 'error' not in row:
            registry[row['path']] = {k: row[k] for k in ('replacement', 'original_sha256', 'replacement_sha256', 'input_sha256', 'before_status', 'after_status', 'gains')}
            registry[row['path']]['after_outcomes'] = [o['outcome'] for o in row['after_unit']['code_objects']]
    result = dict(interpreter=oracle.fingerprint(), checked=len(rows), changed=len(registry), errors=errors, rows=rows)
    (args.work/'summary.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    if not errors:
        (HERE/'table_history'/('compat-'+tag+'.json')).write_text(json.dumps(dict(entries=registry), indent=2)+'\n', encoding='utf-8')
    print(tag, 'checked', len(rows), 'changed', len(registry), 'errors', len(errors), flush=True)
    for row in errors:
        print(row['path'], row['error'], flush=True)
    return int(bool(errors))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--before-driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    return generate(parser.parse_args())

if __name__ == '__main__':
    raise SystemExit(main())
