# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, manager, flag):
    with manager:
        try:
            action(1)
        except:
            if flag:
                return action(2)
        return action(3)
