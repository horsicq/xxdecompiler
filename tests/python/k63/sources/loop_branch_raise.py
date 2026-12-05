# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, report):
    for item in items:
        if item:
            report(item)
            raise ValueError(item)
        else:
            report(3)
    return 9
