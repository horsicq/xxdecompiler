# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def grid(rows, blank):
    return [[cell for cell in row if cell != blank] for row in rows]


def pairs(rows):
    return {key: [value * 2 for value in values] for key, values in rows}
