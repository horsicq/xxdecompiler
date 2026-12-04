# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def first(items, value):
    for item in items:
        if item is value or item == value:
            return item
    return None


def single(items, value):
    for item in items:
        if item is value:
            return True
    return False
