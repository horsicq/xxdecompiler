# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, manager):
    try:
        action()
    except:
        action(1)
    with manager:
        action(2)
