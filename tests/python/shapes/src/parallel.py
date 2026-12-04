# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def rotate(a, b, c):
    a, b, c = b, c, a
    return a, b, c

def effects(first, second, third):
    left, middle, right = first(), second(), third()
    return left, middle, right
