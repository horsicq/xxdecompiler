# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def handle(callable):
    try:
        callable()
    except ValueError, TypeError:
        return 2

def assertion(value):
    assert value
    return value
