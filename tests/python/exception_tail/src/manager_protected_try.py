# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, manager):
    try:
        with manager:
            action(1)
    except OSError:
        action(2)
    return action(3)
