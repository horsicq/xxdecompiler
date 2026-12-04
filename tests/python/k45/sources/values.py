# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def conjunction(a, b, x, y):
    return consume(x if a and b else y)


def disjunction(a, b, x, y):
    return consume(x if a or b else y)


def compound(a, b, c, d, x, y):
    return consume(prefix(), x if (a or b) and (c or d) else y)


def effectful(x, y):
    return consume(x if first() and second() else y)
