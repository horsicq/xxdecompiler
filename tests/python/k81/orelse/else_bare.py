# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p):
    try:
        p(1)
    except:
        p(2)
    else:
        try:
            p(3)
        except:
            p(4)
