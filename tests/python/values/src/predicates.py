# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def conjunction(consume, a, b, c, d):
    return consume(a if c and d else b)


def disjunction(consume, a, b, c, d):
    return consume(a if c or d else b)


def nested_predicate(consume, a, b, c, d, e):
    return consume(a if c and (d or e) else b)


def none_predicate(consume, a, b, c, d):
    return consume(a if c is not None and d else b)


def stored_predicate(a, b, c, d, e):
    result = a if c and (d or e) else b
    return result
