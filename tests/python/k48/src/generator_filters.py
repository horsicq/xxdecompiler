# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K48: generator-expression filters with compound decisions."""


def count(items, value):
    return sum(1 for item in items if item is value or item == value)


def common(items, other):
    return list(item for item in other if item in items or item is None)


def pairs(rows, marker, keep):
    return list((row, cell) for row in rows if row for cell in row if cell is not marker or keep)
