# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def branches(a, b, c):
    if a and (b or c):
        return a < b < c
    elif b:
        return a or b and c
    else:
        return c
def loops(values, flag):
    while flag:
        if values:
            break
        flag -= 1
        continue
    else:
        flag = 4
    for item in values:
        if item:
            continue
        if flag:
            break
    else:
        flag += 1
    return flag
def comprehensions(xs, ys, pairs):
    one = [x + 1 for x in xs if x]
    nested = [[x + y for y in ys] for x in xs]
    unpacked = [(a, b) for a, b in pairs]
    unique = {x + 1 for x in xs if x}
    mapping = {x: x + 1 for x in xs if x}
    return one, nested, unpacked, unique, mapping, x
