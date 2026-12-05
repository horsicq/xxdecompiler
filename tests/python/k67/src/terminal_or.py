# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def same_or_equal(values, expected):
    for value in values:
        if value is expected or value == expected:
            return True
    return False


def contains_or_equal(values, expected):
    for value in values:
        if value in expected or value == expected:
            return True
    return False


def three_terms(values, expected, other):
    for value in values:
        if value is expected or value == expected or value in other:
            return True
    return False


def effectful_operands(values, expected, emit):
    for value in values:
        if value is expected or emit(value) or emit(expected):
            return emit(value)
    return False


def terminal_raise(values, expected, emit):
    for value in values:
        if value is expected or value == expected:
            raise ValueError(emit(value))
    return False
