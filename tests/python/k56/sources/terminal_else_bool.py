# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, value):
    try:
        result = fetch(value)
    except LookupError:
        return 11
    else:
        return result is value or result == 17
