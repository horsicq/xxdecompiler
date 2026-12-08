# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p, q, a):
    try:
        p()
    except KeyError as n:
        with p:
            q(n)
        if a:
            raise ValueError
    q(1)
