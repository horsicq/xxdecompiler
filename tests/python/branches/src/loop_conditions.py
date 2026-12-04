# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def or_condition(values, check):
    for item in values:
        if check(item) or item is None or item in values:
            check(item)
    return values

def and_condition(values, check):
    for item in values:
        if item is not None and check(item) and item in values:
            check(item)
    return values

def positive_identity(values, other, check):
    for item in values:
        if item is other:
            check(item)
    return values

def positive_membership(values, other, check):
    for item in values:
        if item not in other:
            check(item)
    return values

def nested_condition(values, check, a, b):
    for item in values:
        if item:
            if a or b or check(item):
                check(item)
    return values

def loop_else(values, check):
    for item in values:
        if item is None or check(item) or item in values:
            check(item)
    else:
        check(values)
    return values

def explicit_continue(values, check):
    for item in values:
        if item is None:
            continue
        check(item)
    return values

def compound_continue(values, check):
    for item in values:
        first = check(item)
        if not first or not check(first):
            continue
        check(first)
    return values
