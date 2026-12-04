# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original release grammar probes; compile only, never import generated code."""
import argparse
import importlib.util
import types
import dis
import json
import marshal
from pathlib import Path
import subprocess
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import compare_code as oracle

# A compiler rejection below a syntax boundary is required, not skipped.
CASES = {
 'chain_names': (6, 'a = b = c = producer()\n', True),
 'chain_float': (6, 'a = b = c = 1.23456\n', True),
 'chain_fstring': (6, "a = b = c = f'{value}'\n", True),
 'debug_compatible': (6, "text = f'value={value!r}'\n", True),
 'chain_attribute': (6, 'a = owner.value = producer()\n', True),
 'chain_rebinding': (6, 'a = a.value = producer()\n', True),
 'chain_subscript': (6, 'a = values[index()] = producer()\n', True),
 'chain_mixed': (6, 'a = b = owner.value = values[index()] = producer()\n', True),
 'chain_unpack': (6, 'a = (b, c) = producer()\n', True),
 'chain_local': (6, 'def probe(owner, producer):\n a = b = owner.value = producer()\n return a\n', True),
 'dict_set_unpack': (6, 'mapping = {**left, **right}\nvalues = {*left, *right}\n', True),
 'print_keywords': (6, "print(value, sep=':', end='', file=stream, flush=True)\n", True),
 'tuple_display': (6, 'def probe(left, right):\n values = (*left, *right)\n return values\n', True),
 'expanded_prefix': (6, 'def probe(operation, head, tail):\n return operation(head, *tail)\n', True),
 'expanded_multi': (6, 'def probe(operation, left, right):\n return operation(*left, *right)\n', True),
 'expanded_literal_prefix': (6, 'def probe(operation, tail):\n return operation(7, *tail)\n', True),
 'implicit_empty_arguments': (6, 'def probe(operation, mapping):\n return operation(**mapping)\n', True),
 'explicit_empty_arguments': (6, 'def probe(operation, mapping):\n return operation(*(), **mapping)\n', True),

 'parenthesized_starred_return': (6, 'def probe(items):\n return (*items, 7)\n', False),
 'parenthesized_starred_yield': (6, 'def probe(items):\n yield (*items, 7)\n', False),
 'starred_duplicate_literals': (6, 'def probe(items, operation):\n operation(items, items, items)\n return (*items, 7, 7)\n', True),
 'starred_retained_literal': (6, 'def probe(items):\n marker = 7\n return (*items, marker, 7)\n', True),
 'walrus': (8, 'def probe(get):\n if (item := get()):\n  return item\n', False),
 'walrus_assignment': (8, 'def probe(producer):\n a = (b := producer())\n return a, b\n', True),
 'walrus_expression': (8, 'def probe(producer):\n result = (saved := producer()) + saved\n return result\n', True),
 'posonly': (8, 'def probe(a, /, b):\n return a + b\n', False),
 'debug_fstring': (8, "text = f'{value=}'\n", True),
 'with_parentheses': (9, 'def probe(left, right):\n with (left as a, right as b):\n  consume(a, b)\n', False),
 'with_commas': (6, 'def probe(left, right):\n with left as a, right as b:\n  consume(a, b)\n', False),
 'starred_return': (8, 'def probe(items):\n return *items, 7\n', False),
 'starred_yield': (8, 'def probe(items):\n yield *items, 7\n', False),
 'async_comprehension': (6, 'async def probe(items):\n return [item async for item in items]\n', False),
 'async_generator_outside': (7, 'def probe(items):\n return (item async for item in items)\n', False),
 'decorator_dotted_call': (6, '@owner.decorate(option)\ndef probe(value):\n return value\n', False),
 'decorator_expression': (9, '@decorators[0]\ndef probe(value):\n return value\n', False),
 'match': (10, 'def probe(value):\n match value:\n  case [item]:\n   return item\n', False),
 'except_star': (11, 'def probe(action):\n try:\n  action()\n except* ValueError:\n  recover()\n', False),
 'type_alias': (12, 'type Pair[T] = tuple[T, T]\n', False),
 'generic_function': (12, 'def probe[T](value: T) -> T:\n return value\n', False),
 'generic_class': (12, 'class Container[T]:\n pass\n', False),
}

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--driver', type=Path, required=True)
 p.add_argument('--work', type=Path, required=True)
 p.add_argument('--update-snapshots', action='store_true')
 args=p.parse_args(); args.work.mkdir(parents=True, exist_ok=True)
 tag='py%d%d' % sys.version_info[:2]
 expected=Path(__file__).resolve().parent/'release_syntax'/'expected'/tag
 rows=[]
 for name, (minimum, source, complete) in CASES.items():
  try:
   code=compile(source, 'release_syntax/'+name+'.py', 'exec', dont_inherit=True, optimize=0)
  except SyntaxError:
   assert sys.version_info.minor < minimum, (name, sys.version)
   rows.append(dict(name=name, status='compiler_rejected_below_boundary')); continue
  assert sys.version_info.minor >= minimum, (name, 'boundary incorrect')
  pyc=args.work/(name+'.pyc'); out=args.work/(name+'.py')
  pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(8 if sys.version_info.minor==6 else 12)+marshal.dumps(code))
  proc=subprocess.run([str(args.driver.resolve()),str(pyc),str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
  assert proc.returncode in (0,2), (name, proc.stderr)
  unit=json.loads(proc.stdout.decode('utf-8'))
  compile(out.read_bytes(), name, 'exec', dont_inherit=True, optimize=0)
  comparison=oracle.compare_paths(pyc,out,unit=unit)
  assert comparison['status'] in ('verified','incomplete'), (name, comparison, unit)
  assert unit['failed']==0
  assert unit['structured']==sum(r['status']=='verified' for r in comparison['code_objects']), (name, unit, comparison)
  # I3 includes K23's LIST_TO_TUPLE row. Every positive spelling,
  # including 3.9, must now verify completely.
  if complete or (name=='with_commas' and sys.version_info.minor in (6,7,8)):
   assert comparison['status']=='verified', (name,unit,comparison)
  if name.startswith('chain_') or name == 'walrus_assignment': assert b':=' not in out.read_bytes(), name
  snapshot=expected/(name+'.py')
  if args.update_snapshots:
   expected.mkdir(parents=True,exist_ok=True); snapshot.write_bytes(out.read_bytes())
  else: assert snapshot.read_bytes()==out.read_bytes(), ('snapshot',tag,name)
  rows.append(dict(name=name, unit=unit, comparison=comparison))
 mutations=[]
 if sys.version_info.minor in (7,8):
  # The mutated code is sent only to the native reader. Do not disassemble,
  # import or execute the mutation. Its reversed folded pool slots must
  # produce a named refusal, never an invented literal run.
  original=compile('def probe(items, operation):\n operation(items, items, items)\n return (*items, 7, 8)\n','own-unproven-history','exec',dont_inherit=True)
  child=original.co_consts[0]
  slot=next(i for i,v in enumerate(child.co_consts) if type(v) is tuple)
  assert slot==3 and child.co_consts[1:3]==(7,8)
  def replace(code, **changes):
   names=['co_argcount']+(['co_posonlyargcount'] if sys.version_info.minor>=8 else [])
   names+=['co_kwonlyargcount','co_nlocals','co_stacksize','co_flags','co_code','co_consts','co_names',
           'co_varnames','co_filename','co_name','co_firstlineno','co_lnotab','co_freevars','co_cellvars']
   return types.CodeType(*(changes.get(n,getattr(code,n)) for n in names))
  constants=list(child.co_consts)
  constants[slot-2],constants[slot-1]=constants[slot-1],constants[slot-2]
  child=replace(child,co_consts=tuple(constants))
  mutation=replace(original,co_consts=(child,)+original.co_consts[1:])
  pyc=args.work/'unproven_history.pyc'; out=args.work/'unproven_history.py'
  pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(mutation))
  proc=subprocess.run([str(args.driver.resolve()),str(pyc),str(out)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30)
  assert proc.returncode==2,proc.stderr
  unit=json.loads(proc.stdout.decode('utf-8'))
  assert unit['failed']==0 and unit['code_objects'][1]['outcome']=='fallback',unit
  assert unit['code_objects'][1]['reason']=='legacy folded unpack tuple has unproven constant slots',unit
  compile(out.read_bytes(),'own-mutated-output','exec',dont_inherit=True)
  mutations.append(dict(name='unproven_folded_history',unit=unit))
  original=compile('def probe(left, right):\n return (*left, *right)\n','own-call-merge-escape','exec',dont_inherit=True)
  child=original.co_consts[0]; raw=bytearray(child.co_code)
  for item in dis.get_instructions(child):
   if item.opname=='BUILD_TUPLE_UNPACK':
    raw[item.offset]=dis.opmap['BUILD_TUPLE_UNPACK_WITH_CALL']
  child=replace(child,co_code=bytes(raw))
  mutation=replace(original,co_consts=(child,)+original.co_consts[1:])
  pyc=args.work/'escaped_call_tuple.pyc'; out=args.work/'escaped_call_tuple.py'
  pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(mutation))
  proc=subprocess.run([str(args.driver.resolve()),str(pyc),str(out)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30)
  assert proc.returncode==2,proc.stderr
  unit=json.loads(proc.stdout.decode('utf-8'))
  assert unit['failed']==0 and unit['code_objects'][1]['outcome']=='fallback',unit
  assert unit['code_objects'][1]['reason']=='legacy call-only tuple merge escaped its call',unit
  compile(out.read_bytes(),'own-mutated-output','exec',dont_inherit=True)
  mutations.append(dict(name='escaped_call_tuple',unit=unit))
 (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),rows=rows,mutations=mutations),indent=2)+'\n',encoding='utf-8')
 print(tag,len(rows),'release syntax fixtures passed',flush=True)

if __name__=='__main__': main()








