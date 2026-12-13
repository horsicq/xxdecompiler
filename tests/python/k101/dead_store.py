# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K101 fixture: unpacking into a repeated throwaway name (the dead first store becomes POP_TOP on 3.14)."""


def head(text):
    first, _, _ = text.partition(':')
    return first


def tail(text):
    _, _, last = text.rpartition('.')
    return last


def middle(row):
    left, _, _, _, right = row
    return left + right


def names(rows):
    for name, _, _ in rows:
        print(name)


def tags(groups):
    return set(tag for tag, _, _ in groups)


def nested(pair):
    (key, _), _, _ = pair
    return key


def keep(row):
    a, b, _ = row
    return a, b
