# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def or_chain(a, b, c, d):
    if a or b or c or d:
        return a
    return b

def and_chain(a, b, c, d):
    if a and b and c and d:
        return a
    return b

def mixed_left(a, b, c, d):
    if (a or b) and (c or d):
        return a
    return b

def mixed_right(a, b, c, d):
    if (a and b) or (c and d):
        return a
    return b

def mixed_nested(a, b, c, d, e):
    if a and (b or (c and (d or e))):
        return a
    return b

def identity_chain(a, b, c, d):
    if a is b or b is not c or c in d:
        return a
    return b

def none_chain(a, b, c):
    if a is None or b is not None or c:
        return a
    return b

def effect_order(check, container, item):
    if (check(1) and check(2)) or item in container or check(3):
        check(4)
    else:
        check(5)
    return item

def loop_condition(values, check):
    for item in values:
        if check(item) or item is None or item in values:
            check(item)
    return values

def assignment_condition(a, b, c):
    if a or b or c:
        a = b
    else:
        a = c
    return a
