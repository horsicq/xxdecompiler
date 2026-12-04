# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only seed builder for the damaged-pyc generator (CPython 3.6-3.13).

Run with the interpreter whose release the seeds are for, always with -I -B.
It compiles our own fixture sources with compile() and writes a pyc header plus
marshal.dumps() of the module code object. Nothing is executed or imported.
It also writes the release's opcode facts (dis/opcode tables) as JSON, which
the byte-level generator needs for bytecode mutations.

The syntax of this file must stay valid for CPython 3.6.
"""
import argparse
import importlib.util
import json
import marshal
import opcode
import os
import sys
import types


def has_string_set(code, depth=0):
    """True when a set constant holds str/bytes: its marshal order depends on
    hash randomisation, so the seed would not be deterministic."""
    if depth > 200:
        return True
    for value in code.co_consts:
        if type(value) is types.CodeType:
            if has_string_set(value, depth + 1):
                return True
        elif type(value) in (frozenset, tuple):
            stack = [value]
            while stack:
                item = stack.pop()
                if type(item) is frozenset and any(type(x) in (str, bytes, tuple, frozenset) for x in item):
                    return True
                if type(item) in (tuple, frozenset):
                    stack.extend(x for x in item if type(x) in (tuple, frozenset))
    return False


def header():
    if sys.version_info[:2] == (3, 6):
        return importlib.util.MAGIC_NUMBER + bytes(8)
    return importlib.util.MAGIC_NUMBER + bytes(12)


def facts():
    caches = [0] * 256
    if hasattr(opcode, '_inline_cache_entries'):
        entries = opcode._inline_cache_entries
        if isinstance(entries, dict):
            for name, count in entries.items():
                if name in opcode.opmap:
                    caches[opcode.opmap[name]] = count
        else:
            caches = list(entries)[:256] + [0] * max(0, 256 - len(entries))
    return dict(release='%d.%d' % sys.version_info[:2], magic=importlib.util.MAGIC_NUMBER.hex(),
                header=len(header()), opmap=dict(opcode.opmap), have_argument=opcode.HAVE_ARGUMENT,
                extended_arg=opcode.EXTENDED_ARG, hasjrel=sorted(opcode.hasjrel), hasjabs=sorted(opcode.hasjabs),
                caches=caches)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sources', required=True, help='fixture source root (our own MIT fixtures)')
    parser.add_argument('--output', required=True)
    parser.add_argument('--max-bytes', type=int, default=6000)
    parser.add_argument('--facts-only', action='store_true')
    args = parser.parse_args()
    if not (3, 6) <= sys.version_info[:2] <= (3, 13):
        parser.error('CPython 3.6-3.13 required')
    if not os.path.isdir(args.output):
        os.makedirs(args.output)
    with open(os.path.join(args.output, 'facts.json'), 'w') as stream:
        json.dump(facts(), stream, indent=1, sort_keys=True)
    written = 0
    if not args.facts_only:
        paths = []
        for root, dirs, files in os.walk(args.sources):
            dirs.sort()
            for name in sorted(files):
                if name.endswith('.py'):
                    paths.append(os.path.join(root, name))
        for path in paths:
            relative = os.path.relpath(path, args.sources).replace(os.sep, '/')
            with open(path, 'rb') as stream:
                data = stream.read(1 << 20)
            try:
                code = compile(data, relative, 'exec', dont_inherit=True, optimize=0)
            except (SyntaxError, ValueError, TypeError, OverflowError, RecursionError, MemoryError):
                continue
            if has_string_set(code):
                continue
            body = header() + marshal.dumps(code)
            if len(body) > args.max_bytes:
                continue
            name = relative[:-3].replace('/', '__') + '.pyc'
            with open(os.path.join(args.output, name), 'wb') as stream:
                stream.write(body)
            written += 1
    print(json.dumps(dict(release='%d.%d' % sys.version_info[:2], seeds=written)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
