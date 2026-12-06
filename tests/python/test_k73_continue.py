# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 2.7 threaded else-continue controls and hostile mutations."""
from __future__ import print_function
import argparse, dis, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
import test_i4fix_review as runner

SOURCE = ('def f(xs):\n for x in xs:\n  if x:\n   use(x)\n'
          '  else:\n   continue\n  other(x)\n')

def change(code, offset, opcode=None, arg=None):
    raw = bytearray(code.co_code)
    if opcode is not None:
        raw[offset] = dis.opmap[opcode]
    if arg is not None:
        raw[offset + 1], raw[offset + 2] = arg & 255, arg >> 8
    return support.replace(code, co_code=''.join(chr(x) for x in raw))

def cases():
    code = support.module(SOURCE)
    yield 'for_else_continue', code, 'verified'
    yield 'negated_else_continue', support.module(SOURCE.replace('if x:', 'if not x:')), 'verified'
    yield 'while_else_continue', support.module(SOURCE.replace('for x in xs:', 'while xs:')), 'verified'
    changes = [
        ('wrong_dead_jump_kind', lambda c: change(c, 32, 'CONTINUE_LOOP')),
        ('wrong_dead_jump_target', lambda c: change(c, 32, arg=10)),
        ('wrong_branch_target', lambda c: change(c, 16, arg=10)),
        ('branch_enters_dead_continue', lambda c: change(c, 16, arg=32)),
        ('loop_entry_into_then', lambda c: change(c, 45, arg=19)),
        ('loop_entry_into_dead_continue', lambda c: change(c, 45, arg=32)),
        ('wrong_exit_target', lambda c: change(c, 29, arg=0)),
        ('wrong_exit_kind', lambda c: change(c, 29, 'JUMP_ABSOLUTE', 35)),
        ('understated_stack', lambda c: support.replace(c, co_stacksize=c.co_stacksize-1)),
        ('overstated_stack', lambda c: support.replace(c, co_stacksize=c.co_stacksize+1)),
        ('unknown_flags', lambda c: support.replace(c, co_flags=c.co_flags | 128)),
        ('disabled_optimizer', lambda c: support.replace(c, co_lnotab='\xff\x00')),
    ]
    for name, transform in changes:
        yield name, support.rebuild(code, 'f', transform), 'refused'

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True)
    p.add_argument('--work', required=True)
    a = p.parse_args()
    if not os.path.isdir(a.work): os.makedirs(a.work)
    bad = []
    for name, code, expect in cases():
        row = runner.run_case(a.driver, a.work, name, code)
        errors = runner.problems(row, expect)
        print(name, row['status'], errors)
        if errors: bad.append((name, errors))
    assert not bad, bad

if __name__ == '__main__': main()
