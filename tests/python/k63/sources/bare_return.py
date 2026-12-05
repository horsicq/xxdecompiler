# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key):
    try:
        value = fetch(key)
    except:
        return 5
    return value
