# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: rotated while loops whose compound condition ends in a negated conjunct.


def trim(screen, y):
    while y >= 0 and not screen[y]:
        y -= 1
    return y


def skip_blank(lines, i, n):
    while i < n and not lines[i].strip():
        i += 1
    return i
