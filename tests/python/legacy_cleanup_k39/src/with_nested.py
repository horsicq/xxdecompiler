# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x, y):
    with x:
        with y as value:
            return value()
