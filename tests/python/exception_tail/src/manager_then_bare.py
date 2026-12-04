# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, manager):
    with manager:
        action(1)
    try:
        action(2)
    except:
        action(3)
