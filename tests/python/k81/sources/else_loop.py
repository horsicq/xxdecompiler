# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p):
    try:
        p(1)
    except KeyError as e:
        raise ValueError(e)
    except OSError:
        p(2)
    else:
        for x in p:
            p(x)
    p(5)
