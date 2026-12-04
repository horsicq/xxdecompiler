# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        x()
    except ValueError:
        return (0, 1, 2, 3, 4, 5, 6, 7)
