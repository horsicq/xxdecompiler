# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def final_fragment(items, emit):
    try:
        for item in items:
            if item.a:
                emit(item)
    finally:
        emit(None)
    return items


def final_forward(flag, emit):
    try:
        if flag:
            emit(flag)
        else:
            emit(None)
        emit(flag)
    finally:
        emit(None)
    return flag


def manager_forward(manager, flag, emit):
    with manager:
        if flag:
            emit(flag)
        else:
            emit(None)
        emit(flag)
    return flag
