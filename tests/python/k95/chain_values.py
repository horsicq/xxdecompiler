# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95 fixture: a chained comparison as the last operand of a value and/or."""


def is_scalar(point):
    return (0 <= point <= 55295) or (57344 <= point <= 1114111)


def is_hex(c):
    return c.isdigit() or (65 <= ord(c) <= 70) or (97 <= ord(c) <= 102)


def ranged(c, enabled):
    return enabled and 0 <= c <= 5


def stored(c, enabled):
    found = enabled or 0 <= c <= 5
    return found


def nested(c, d, e):
    return d or e and 0 <= c <= 5


def control_first(c):
    return 0 <= c <= 5 or c == 9


def near_call(c, d):
    """Near miss: the join continues with a call, not a copied exit."""
    return report(d or 0 <= c <= 5)
