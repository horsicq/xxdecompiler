# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, mode):
    if mode:
        try:
            fetch(key)
        except LookupError:
            raise ValueError(key)
    elif key:
        fetch(mode)
    else:
        fetch(3)
    return key
