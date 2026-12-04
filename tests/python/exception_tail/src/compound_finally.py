# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, first, second):
    try:
        action(1)
    finally:
        if first and second:
            action(2)
        action(3)
