# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, first, second, value):
    try:
        action(1)
        return value
    finally:
        if first and second:
            action(2)
        action(3)
