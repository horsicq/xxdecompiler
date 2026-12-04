# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def pair(prefix, a, b, c):
    return prefix, (a and b) or c

def argument(prefix, a, b, c):
    return consume(prefix, (a or b) and c)

def many(a, b, c, d, e):
    return (a and b and c and d) or e

def many_or(a, b, c, d, e):
    return (a or b or c or d) and e

def stored(a, b, c):
    result = (a and b) or c
    return result

def effects(prefix):
    return prefix, (first() and second()) or third()

def compared(prefix, n):
    return prefix, (n != 7 and 'different') or 'equal'

def in_loop(items):
    for a, b, c in items:
        consume((a and b) or c)
