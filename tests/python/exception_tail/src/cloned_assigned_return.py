# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag):
    try:
        if flag is None:
            value = action(1)
        else:
            value = action(2)
    except LookupError:
        return action(3)
    return value
