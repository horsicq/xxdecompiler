# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value):
    match value:
        case -1:
            return 1
        case -2.5:
            return 2
        case b"value":
            return 3
        case _:
            return 0
