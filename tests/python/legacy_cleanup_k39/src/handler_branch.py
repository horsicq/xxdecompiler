# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        x()
    except ValueError:
        if x:
            return x()
        return x
