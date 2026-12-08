# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs, ys, p, q):
    for x in xs:
        for y in ys:
            try:
                p(y)
            except KeyError as e:
                raise ValueError(e)
            q(y)
        q(x)
