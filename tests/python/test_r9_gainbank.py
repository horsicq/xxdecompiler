# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Required gainbank witnesses on exact, compile-only installed stdlib bodies."""
import argparse, ast, json, sys, sysconfig, textwrap
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.path.insert(0, str(HERE / 'k76'))
import edits as E
MINOR = sys.version_info[1]
CASES = {
    11: [('idlelib/help.py', 'HelpParser.handle_data', [('jump', 55, 61)]),
         ('inspect.py', 'getmodule', [('jump', 176, 184)]),
         ('nntplib.py', 'NNTP.login', [('jump', 99, 108), ('jump', 99, 113)])],
    14: [('importlib/_bootstrap.py', '_load_backward_compatible', [('jump', 83, 92)])],
}


def definition(nodes, names):
    node = next(n for n in nodes if isinstance(n, (ast.ClassDef, ast.FunctionDef)) and n.name == names[0])
    return definition(node.body, names[1:]) if len(names) > 1 else node


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    root = Path(sysconfig.get_path('stdlib'))
    records, failures = [], []
    for relative, qualified, mutations in CASES[MINOR]:
        source = (root / relative).read_text(encoding='utf-8-sig')
        scopes = qualified.split('.')[:-1]; name = qualified.split('.')[-1]
        node = definition(ast.parse(source).body, qualified.split('.'))
        lines = source.splitlines(True)
        body = textwrap.dedent(''.join(lines[node.lineno - 1:node.end_lineno]))
        base_module = E.H.module
        def module(text, name='<r9-gainbank>'):
            prefix = ''.join('    ' * i + 'class ' + scope + ':\n' for i, scope in enumerate(scopes))
            return base_module(prefix + textwrap.indent(text, '    ' * len(scopes)), name)
        E.H.module = module
        try:
            original = next(c for c in E.tree(base_module(source, relative)) if getattr(c, 'co_qualname', c.co_name) == qualified)
            extracted = next(c for c in E.tree(module(body)) if getattr(c, 'co_qualname', c.co_name) == qualified)
            comparison = E.oracle.compare_objects(original, extracted)
            if comparison['status'] != 'verified':
                failures.append(dict(name=qualified, error='extraction differs', comparison=comparison))
                continue
            for mutation in [('none',)] + mutations:
                rows, status = E.run_batch(a.driver.resolve(), a.work, '%03d_%s' % (len(records), name),
                                          name, body, [mutation], False)
                want = 'verified' if mutation == ('none',) else 'refused'
                record = dict(name=qualified, mutation=list(mutation), want=want, rows=rows, module_status=status)
                records.append(record)
                if len(rows) != 1 or (want == 'verified' and rows[0]['status'] != 'verified') or (
                        want == 'refused' and rows[0]['status'] not in ('fallback', 'failed')):
                    failures.append(record)
        finally:
            E.H.module = base_module
    (a.work / 'summary.json').write_text(json.dumps(dict(records=records, failures=failures), indent=1) + '\n')
    for failure in failures: print('FAIL', failure)
    print('R9 gainbank 3.%d: %d cases, %d failures' % (MINOR, len(records), len(failures)))
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
