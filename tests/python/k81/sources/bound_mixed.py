# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p):
    try:
        p(1)
        return 2
    except KeyError as a:
        p(2)
        raise ValueError
    except OSError:
        p(3)
        raise ValueError
