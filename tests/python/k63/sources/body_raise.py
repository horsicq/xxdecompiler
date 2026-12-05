# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(check, key, report):
    try:
        check(key)
        raise ValueError(key)
    except LookupError:
        report(key)
    return key
