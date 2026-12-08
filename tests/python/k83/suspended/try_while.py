# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A constant-test loop that yields inside try, ended by the handler."""
# k83-releases: 36 37 (3.8 refuses the protected constant-test loop for another reason)


def f(self):
    i = 0
    try:
        while True:
            v = self[i]
            yield v
            i += 1
    except IndexError:
        return
