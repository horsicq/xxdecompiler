# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(guard, key, report):
    with guard:
        report(key)
        raise ValueError(key)
    return key
