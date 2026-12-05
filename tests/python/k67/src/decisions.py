# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def negative_guard(flag, other, emit):
    if not flag and other:
        try:
            emit(flag)
        except ValueError:
            emit(other)
    return other


def decision_three(first, second, third, emit):
    if first or not second or third:
        try:
            emit(first)
        except ValueError:
            emit(second)
    else:
        emit(third)
    return second
