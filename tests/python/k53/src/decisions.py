# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: decisions whose last test leaves on true, and chained
# comparisons with a terminal true suite.


def check_ready(self):
    if not self.width or not self.height or not self.depth:
        raise ValueError('not all dimensions set')
    return self.width * self.height * self.depth


def pick(a, b, c):
    if a and b and not c:
        return 'ab'
    return 'other'


def item(items, index):
    if 0 <= index < len(items):
        return items[index]


def clamp_code(code):
    value = ord(code)
    if 0xD800 <= value <= 0xDFFF:
        return 0xFFFD
    return value


def bounded(low, value, high):
    if low < value <= high:
        raise OverflowError(value)
    result = scale(value, 3)
    return result


def scale(value, factor):
    return value * factor
