# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def while_and(a, b, emit):
    while a and b:
        emit(a)
    return b

def while_or(a, b, emit):
    while a or b:
        emit(a)
    return b

def while_mixed(a, b, c, emit):
    while (a or b) and c:
        emit(a)
    return b

def while_else(a, b, emit):
    while a and b:
        if emit(a):
            break
        emit(b)
    else:
        emit(a)
    return b

def while_continue(a, b, emit):
    while a and b:
        if emit(a):
            continue
        emit(b)
    return b
