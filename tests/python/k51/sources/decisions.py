# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def conjunction_entry(a, b, c):
    if a and (b or c):
        record(a)
    return c


def identity_terms(a, b, c, d, e):
    if (a is b or c) and (d or e):
        record(a)
    return b


def membership_terms(items, key, ready, enabled, changed):
    if (key in items or ready) and (enabled or changed):
        record(key)
    return ready


def called_terms(a, b, c):
    if probe(a) and (probe(b) or probe(c)):
        record(a)
    return b


def arithmetic_terms(a, b, c, d):
    if a + b and (c or d):
        record(a)
    return b


def nested_definition(a, b, c):
    if a and (b or c):
        def result(value):
            return value + a
        return result
    return None
