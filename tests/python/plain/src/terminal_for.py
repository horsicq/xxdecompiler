# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def terminal_member(values, other):
    for value in values:
        if value in other:
            return value
    return other

def terminal_identity(values, other):
    for value in values:
        if value is not other:
            raise other
    return other

def terminal_not_member(values, other):
    for value in values:
        if value not in other:
            return value
    return other

def terminal_same(values, other):
    for value in values:
        if value is other:
            return value
    return other

def numeric_break_copy(values, limit):
    result = []
    for value in values:
        result.append(value)
        if value >= limit:
            break
    return result
