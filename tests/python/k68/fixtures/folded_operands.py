# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def power_seed(value):
    limit = 2 ** 31 - 1
    if value > limit:
        return 2
    return value


def shifted_seed(value):
    limit = 1 << 20
    if value > limit:
        return 1
    return value


def repeated_seed(value):
    marker = '=' * 24
    if value:
        return marker
    return '='


def protected_seed(value, receiver):
    limit = 1 << 22
    try:
        receiver.value = value
    except LookupError:
        return limit
    return 1


def protected_repeat(value, receiver):
    marker = '~' * 16
    try:
        receiver.value = value
    except LookupError:
        return marker
    return '~'


def folded_suffix(value):
    if value < 1 << 8:
        return 1
    if value < 1 << 16:
        return 2
    return 1 << 32
