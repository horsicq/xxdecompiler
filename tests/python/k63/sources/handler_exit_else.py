# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(table, key, report):
    try:
        entry = table[key]
    except KeyError:
        raise ValueError(key)
    else:
        report(entry)
    report(key)
    return key
