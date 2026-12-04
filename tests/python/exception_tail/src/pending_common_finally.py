# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag, value):
    try:
        return value
    finally:
        if flag:
            action(1)
        else:
            action(2)
        action(3)
