# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, fetch, report):
    for item in items:
        try:
            value = fetch(item)
        except LookupError:
            raise ValueError(item)
        report(value)
    return 7
