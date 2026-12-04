# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def comparison_condition(a, b, c, emit):
    if a < b < c:
        emit(a)
    return b

def comparison_effects(a, b, c, emit):
    if emit(a) < emit(b) < emit(c):
        emit(a)
    return b

def comparison_many(a, b, c, d, emit):
    if a < b <= c != d:
        emit(a)
    return b

def comparison_member(a, b, c, emit):
    if a is b in c:
        emit(a)
    return b

def implicit_action(a, b, c, emit):
    if a < b < c:
        emit(a)

def retained_comparison_value(a, b, c):
    return a < b < c

