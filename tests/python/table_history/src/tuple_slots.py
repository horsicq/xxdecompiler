# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def folded_tuple(flag, value):
    if flag:
        value = (17, 23, 29)
    return value, 17


def typed_keys(flag, value):
    if flag:
        return {True: value, 1: 31, 'extra': 37}
    return {False: 41, 0: value, 'extra': 43}


def signed_zero(flag, value):
    if flag:
        value = (-0.0, 0.0, 47)
    return value, -0.0, 0.0
