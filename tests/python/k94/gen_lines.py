# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K94 fixture: 3.14 generator expression and comprehension line layout (compile only)."""


def present(values):
    return any(v for v in values
               if v is not None)


def chained(groups, out):
    out.extend(
        g for g in itertools.chain(*groups)
        if g)


def one_line(values):
    return list(v for v in values if v > 1)


def two_filters(values):
    return list(v for v in values
                if v > 1
                if v < 9)


def restore(rows, key):
    total = [r for r in rows]
    count = len(total)
    return count, key


def record(code, text, name):
    entry = (len(text),
             None,
             [line + '\n' for line in text.splitlines()],
             name)
    pending = [code]
    return entry, pending

