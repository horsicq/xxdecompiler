# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, handle):
    try:
        fetch(1)
    except ValueError:
        handle(2)
    else:
        try:
            fetch(3)
        except TypeError:
            handle(4)
    handle(5)
