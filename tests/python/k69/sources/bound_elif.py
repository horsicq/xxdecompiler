# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        act(x)
    except Error as e:
        use(e)
    except Other:
        recover(x)
    else:
        good(x)
    done()
