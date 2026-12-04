# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def false_argument(consume, a):
    return consume(a and False)


def true_argument(consume, a):
    return consume(a or True)


def constant_tail(consume, a, b, c):
    return consume((a and b) or (c and False))


def nested_constant(consume, a, b, c, d):
    return consume(a if c else b if d else None)
