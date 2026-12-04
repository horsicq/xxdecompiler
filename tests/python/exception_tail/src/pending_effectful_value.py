# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag):
    try:
        return action(1)
    finally:
        if flag:
            action(2)
        else:
            action(3)
