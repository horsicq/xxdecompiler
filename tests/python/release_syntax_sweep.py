# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile every native output with the matching CPython, without executing it."""
import argparse
import collections
import concurrent.futures
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import time


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--console', type=Path, required=True)
    p.add_argument('--inputs', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    args = p.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    paths = sorted(args.inputs.rglob('*.pyc'))
    start = time.monotonic()
    def run(pair):
        index, path = pair
        out = args.output / ('%05d.py' % index)
        row = dict(input=path.relative_to(args.inputs).as_posix(), sha256=hashlib.sha256(path.read_bytes()).hexdigest())
        try:
            if path.read_bytes()[:4] != importlib.util.MAGIC_NUMBER:
                raise ValueError('input magic does not match interpreter')
            if out.exists():
                out.unlink()
            command = [str(args.console.resolve()), str(path), '--syntax', 'source', '--report', '--output', str(out)]
            proc = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
            row['native_exit'] = proc.returncode
            reports = [json.loads(line) for line in proc.stdout.decode('utf-8').splitlines() if line.startswith('{')]
            if proc.returncode not in (0, 1, 2):
                raise ValueError('native crash: %d' % proc.returncode)
            if not out.exists():
                row.update(status='refused', reason=proc.stderr.decode('utf-8', errors='replace'))
                return row
            unit = reports[-1]
            assert proc.returncode in (0, 2), 'native refusal unexpectedly emitted source'
            assert len(unit['code_objects']) == sum(unit[k] for k in ('structured','fallback','failed'))
            assert unit['complete'] == (proc.returncode == 0)
            for outcome in ('structured','fallback','failed'):
                assert unit[outcome] == sum(r['outcome'] == outcome for r in unit['code_objects'])
            out.with_suffix('.unit.json').write_text(json.dumps(unit, indent=2)+'\n', encoding='utf-8')
            row['unit'] = unit
            data = out.read_bytes()
            row['source_sha256'] = hashlib.sha256(data).hexdigest()
            try:
                compile(data, row['input'], 'exec', dont_inherit=True, optimize=0)
            except (SyntaxError, ValueError, TypeError, OverflowError, MemoryError, RecursionError, SystemError) as exc:
                row.update(status='does_not_compile', reason=str(exc))
            else:
                row.update(status='compiles', equivalence='not checked by this syntax-only sweep')
        except subprocess.TimeoutExpired:
            row.update(status='timeout', reason='native timeout')
        except Exception as exc:
            row.update(status='harness_error', reason=repr(exc))
        return row
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows = list(pool.map(run, enumerate(paths)))
    totals = dict(collections.Counter(r['status'] for r in rows))
    result = dict(interpreter=sys.version, executable=sys.executable, magic=importlib.util.MAGIC_NUMBER.hex(),
                  console_sha256=hashlib.sha256(args.console.read_bytes()).hexdigest(), seconds=time.monotonic()-start,
                  inputs=len(paths), totals=totals, rows=rows)
    (args.output/'summary.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({k:v for k,v in result.items() if k != 'rows'}, indent=2), flush=True)
    for r in rows:
        if r['status'] not in ('compiles', 'refused'):
            print(r['input'], r['status'], r.get('reason'), flush=True)
    return int(any(r['status'] not in ('compiles','refused') for r in rows))

if __name__ == '__main__':
    sys.exit(main())


