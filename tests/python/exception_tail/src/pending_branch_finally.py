# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag, value):
    try:
        action(1)
        return value
    finally:
        if flag:
            action(2)
        else:
            action(3)
