# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def mixed(first, second, probe):
    if first and second and not probe():
        return 17
    return 23

def negative(first, second):
    if not first or not second[0]:
        raise ValueError('missing item')
    return second

def optional(limit):
    if limit == 0 or limit is None:
        raise ValueError('limit')
    return limit
