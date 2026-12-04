# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: the last nested test of an if arm jumps straight to the if/else join (3.12 jump threading).


def scan(data, n, j):
    while j < n:
        c = data[j]
        if c == "<":
            j = j + 2
            if j < 0:
                return j
        elif c == "%":
            j = j + 1
        else:
            j = j + 3
    return -1


def scan_two(data, n, j):
    while j < n:
        c = data[j]
        if c == "<":
            j = j + 2
            if j < 0:
                return j
        else:
            j = j + 3
    return -1
