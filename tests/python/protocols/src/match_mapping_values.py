# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value):
    match value:
        case {keys.first: a, keys.second: b, **rest}:
            return a, b, rest
        case _:
            return None
