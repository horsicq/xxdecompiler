# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, handle, flag):
    try:
        fetch()
    except ValueError:
        return handle(1)
    except TypeError:
        handle(2)
    else:
        if flag:
            handle(3)
    handle(4)
