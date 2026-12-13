# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K99: `if not a and b:` with an else suite; on 3.7-3.9 the first term jumps
# on the true value to the else suite. Identity and membership terms are
# included (their negation folds into the complementary operator).
def round_sign(number, context):
    if not number and context.rounding != 3:
        result = number.copy_abs()
    else:
        result = number.copy_negate()
    return result


def mode(empty, value):
    if not empty and value:
        label = 'full'
    else:
        label = 'empty'
    return label


def not_identity(a, b, c):
    if not a is b and c:
        x = 1
    else:
        x = 2
    return x


def not_member(a, b, c):
    if not a and b not in c:
        x = 1
    else:
        x = 2
    return x


def three_terms(a, b, c):
    if not a and b or c:
        x = 1
    else:
        x = 2
    return x


def grouped(a, b, c):
    if not a and (b or c):
        x = 1
    else:
        x = 2
    return x


def in_loop(items, a, b):
    for item in items:
        if not a and b:
            x = item
        else:
            break
    return x


def retry_loop(a, b, c):
    while c:
        if not a and b:
            x = 1
        else:
            continue
    return x
