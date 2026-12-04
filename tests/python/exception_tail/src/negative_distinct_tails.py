# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag):
    try:
        action(1)
    except LookupError:
        if flag:
            return action(2)
        return action(3)
    return action(4)
