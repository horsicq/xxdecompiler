# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    with manager(x):
        use(x)
    try:
        act(x)
    except:
        recover(x)
    done()
