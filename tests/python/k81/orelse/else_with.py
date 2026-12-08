# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p):
    try:
        p(1)
    except KeyError:
        raise ValueError
    except OSError:
        p(2)
    else:
        with p:
            p(7)
    p(5)
