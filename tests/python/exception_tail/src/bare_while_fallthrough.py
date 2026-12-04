# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, predicate):
    while predicate():
        try:
            action(1)
        except:
            action(2)
        action(3)
