# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def guarded_choice(a, b, c, d, emit):
    try:
        if (a or b or c) and d:
            emit(a)
    except LookupError:
        emit(b)
    return c


def loop_guard(items, emit):
    for item in items:
        try:
            if (item.a or item.b or item.c) and item.d:
                emit(item)
        except LookupError:
            emit(None)
    return items


def protected_loop(items, emit):
    try:
        for item in items:
            if (item.a or item.b or item.c) and item.d:
                emit(item)
    except LookupError:
        emit(None)
    return items


def outside_guard(a, b, c, d, emit):
    if (a or b or c) and d:
        emit(a)
    try:
        emit(b)
    except LookupError:
        emit(c)
    return a


def handler_guard(a, b, c, d, emit):
    try:
        emit(a)
    except LookupError:
        if (a or b or c) and d:
            emit(b)
    return c
