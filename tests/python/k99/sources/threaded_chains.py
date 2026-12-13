# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K99: 3.7-3.9 chained comparisons in conditions whose exits the peephole
# pass threaded through a jump: through the exit jump of the enclosing arm,
# or through the jump of a following `continue`.
def classify(flag, value, limit):
    if flag:
        if 0 <= value < 5:
            return 2
    elif limit:
        return 5


def bucket(flag, value, limit):
    if flag:
        if 0 <= value < 5:
            x = 2
    elif limit:
        x = 5
    return x


def check_range(flag, value, report):
    if flag:
        if not (0 <= value <= flag):
            report()
    else:
        value = 3
    return value


def last_good(items, limit):
    best = None
    for item in items:
        if not 0 <= item < limit:
            continue
        best = item
    return best


def draw(source, base):
    while 1:
        u = source()
        if not 1 < u < 9:
            continue
        base = 3
        return u + base


def compound(f, g, h):
    if not (f.x & 3 and g[0] is h and g[2] is None):
        f()


def either(a, b):
    if a or 8 <= b < 10:
        a = 2
    return a
