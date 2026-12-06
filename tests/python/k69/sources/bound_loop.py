# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs):
    for x in xs:
        try:
            act(x)
        except Error as e:
            use(e)
    done()
