# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def managed_guard(manager, a, b, c, d, emit):
    with manager:
        if (a or b or c) and d:
            emit(a)
    return b


def managed_loop(manager, items, emit):
    with manager:
        for item in items:
            if (item.a or item.b or item.c) and item.d:
                emit(item)
    return items


def final_guard(a, b, c, d, emit):
    try:
        if (a or b or c) and d:
            emit(a)
    finally:
        emit(b)
    return c


def final_loop(items, emit):
    try:
        for item in items:
            if (item.a or item.b or item.c) and item.d:
                emit(item)
    finally:
        emit(None)
    return items
