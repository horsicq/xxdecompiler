# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs, p, q, a):
    for x in xs:
        try:
            p(x)
        except KeyError as n:
            q(n)
            if a:
                raise ValueError
        q(x)
