# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, choose, left, right):
    try:
        result = fetch(left if choose else right)
    except LookupError:
        return 11
    else:
        return result
