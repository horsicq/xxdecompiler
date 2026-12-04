# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def decision_nested(a, b, c, emit):
    if a or b or c:
        if a:
            return emit(b)
        if b:
            return emit(c)
    return a

def decision_compares(a, b, c, emit):
    if a or b or c:
        if a == b:
            return emit(b)
        if b == c:
            return emit(c)
    return a
