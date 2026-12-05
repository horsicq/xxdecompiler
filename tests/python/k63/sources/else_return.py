# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(table, key, scale):
    try:
        entry = table[key]
    except KeyError:
        raise ValueError(key)
    else:
        return entry.render(scale)
