# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    if x:
        try:
            act(x)
        except Error:
            recover(x)
    else:
        use(x)
    done()
