# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def conditional_argument(a, b, c, emit):
    return emit(b if a else c)

def conditional_negative(a, b, c, emit):
    return emit(b if not a else c)

def conditional_none(a, b, emit):
    return emit(b if a is None else a)

def conditional_operand(a, b, c, value):
    return value + (b if a else c)

def value_after_raising_guard(stop, error, pick, left, right):
    if stop:
        raise error
    return left if pick else right
