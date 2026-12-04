# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(flag, step, value):
    try:
        step(value)
    except LookupError:
        if flag:
            raise ValueError
        else:
            raise TypeError
    return 17
