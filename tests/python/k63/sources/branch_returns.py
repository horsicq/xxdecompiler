# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, flag):
    try:
        value = fetch(key)
    except LookupError:
        raise ValueError(key)
    if flag:
        return value
    else:
        return key
