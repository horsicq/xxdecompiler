# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value, items):
    try:
        if value not in items:
            raise AssertionError
    except (ValueError, AssertionError):
        raise RuntimeError(value)
