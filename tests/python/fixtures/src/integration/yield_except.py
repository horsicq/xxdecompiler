# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def recover(value):
    try:
        yield value
    except ValueError:
        yield 1
