# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, left, right):
    try:
        if left:
            if right:
                value = action(1)
            else:
                value = action(2)
        else:
            value = action(3)
    except LookupError:
        return None
    return value
