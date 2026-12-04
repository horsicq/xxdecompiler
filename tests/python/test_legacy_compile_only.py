# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile legacy raw output and reject malformed input, without execution.

The old behavior-execution roundtrip remains unchanged and is excluded by the
campaign policy. This separate gate claims syntax/reader coverage only.
"""
import argparse
import ast
import importlib.util
import json
from pathlib import Path
import py_compile
import subprocess
import sys


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--generator',required=True,type=Path)
    p.add_argument('--fixture-script',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    args=p.parse_args();args.work=args.work.resolve();args.work.mkdir(parents=True,exist_ok=True)
    # Read our MIT harness's literal data as AST. Never import/run the harness.
    tree=ast.parse(args.fixture_script.read_text(encoding='utf-8-sig'))
    source=next(n.value.value for n in tree.body if isinstance(n,ast.Assign)
                and any(isinstance(t,ast.Name) and t.id=='SOURCE' for t in n.targets)
                and isinstance(n.value,ast.Constant) and isinstance(n.value.value,str))
    source_tree=ast.parse(source)
    expected={n.name for n in source_tree.body if isinstance(n,ast.FunctionDef)}-{'unsafe'}
    original=args.work/'fixture.py';pyc=args.work/'fixture.pyc';output=args.work/'generated.py'
    original.write_text(source,encoding='utf-8')
    py_compile.compile(str(original),cfile=str(pyc),doraise=True)
    flags=getattr(subprocess,'CREATE_NO_WINDOW',0)
    proc=subprocess.run([str(args.generator.resolve()),str(pyc),str(output)],capture_output=True,timeout=30,creationflags=flags)
    if proc.returncode:raise AssertionError('legacy generator: '+str(proc.returncode)+proc.stderr.decode(errors='replace'))
    generated=output.read_bytes()
    compile(generated,str(output),'exec',dont_inherit=True)
    emitted={n.name for n in ast.parse(generated).body if isinstance(n,ast.FunctionDef)}
    if not expected <= emitted:raise AssertionError('missing raw definitions: '+repr(sorted(expected-emitted)))
    independent=next(n for n in ast.parse(generated).body if isinstance(n,ast.FunctionDef) and n.name=='raw_latest')
    independent_ast=ast.dump(ast.Module(body=[independent],type_ignores=[]))
    data=pyc.read_bytes()
    for i,damaged in enumerate((data[:16],data[:-1],data[:16]+b'r\xff\xff\xff\xff',data+b'junk')):
        broken=args.work/('broken%d.pyc'%i);target=args.work/('broken%d.py'%i)
        broken.write_bytes(damaged)
        if target.exists():target.unlink()
        run=subprocess.run([str(args.generator.resolve()),str(broken),str(target)],capture_output=True,timeout=10,creationflags=flags)
        if run.returncode not in (1,2):raise AssertionError('malformed raw input was not refused safely')
        # The existing C generator prints its independent static raw_latest
        # test before opening a requested pyc. No definition may come from a
        # rejected file; compare the static prefix as syntax, never run it.
        if target.exists() and ast.dump(ast.parse(target.read_bytes())) != independent_ast:
            raise AssertionError('malformed input contributed source definitions')
    result={'release':sys.version,'magic':importlib.util.MAGIC_NUMBER.hex(),'source_bytes':len(generated),
            'raw_functions_compiled':len(emitted),'required_functions':len(expected),'malformed_cases':4,
            'semantics':'not checked; no fixture or generated source was executed'}
    (args.work/'compile-only.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))
    return 0


if __name__=='__main__':raise SystemExit(main())
