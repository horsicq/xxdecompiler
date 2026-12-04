# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag):
    while flag:
        try:
            try:
                action()
            except LookupError:
                action(1)
        except:
            action(2)
