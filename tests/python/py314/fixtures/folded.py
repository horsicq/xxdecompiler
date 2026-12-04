# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
LIMITS = ('low', 'high')


def negative(value, scale=-2, names=('a', 'b')):
    if value < -1:
        return value * -0.5
    return (value, scale, names, -3)


def items(values):
    total = [value.size for value in values if value]
    return {key: -1 for key in total}
