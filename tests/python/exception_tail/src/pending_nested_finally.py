# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, left, right, value):
    try:
        return value
    finally:
        if left:
            if right:
                action(1)
            else:
                action(2)
        else:
            action(3)
