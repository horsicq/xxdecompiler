# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def arguments(left, middle, right):
    return sink(
        left,
        middle,
        right,
    )

def arithmetic(left, middle, right):
    return (left +
            middle * right)

def pair(left, right):
    return (left,
            right)

def store_operand(left, right):
    return (left,
            (saved := right))
