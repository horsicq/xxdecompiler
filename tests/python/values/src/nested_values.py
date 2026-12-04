# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def nested_argument(consume, a, b, c, d, e):
    return consume(a if c else b if d else e)


def nested_true_argument(consume, a, b, c, d, e):
    return consume((a if c else b) if d else e)


def loaded_continuation(consume, a, b, c, e):
    return consume((a if c else b) + e)


def subscript_argument(consume, items, a, b, c, d, e):
    return consume(items[a if c else b if d else e])


def formatting_argument(consume, a, b, c, d, e):
    return consume(f'{a if c else b if d else e}')


def boolean_nested(consume, a, b, c, e):
    return consume(a and (b if c else e))


def stored_boolean(a, b, c, e):
    value = a and (b if c else e)
    return value
