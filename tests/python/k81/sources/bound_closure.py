# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p, q):
    try:
        p()
    except KeyError as e:
        return lambda: e
    q(1)
