# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value):
    match value:
        case Pair(first, second) if first > 0:
            return second
