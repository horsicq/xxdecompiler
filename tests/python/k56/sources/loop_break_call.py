# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, step):
    for value in items:
        try:
            step(value)
        except LookupError:
            step(11)
        if step(value):
            break
    return 17
