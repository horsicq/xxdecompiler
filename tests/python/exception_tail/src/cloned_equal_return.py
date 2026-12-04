# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag, value):
    try:
        if flag:
            action(1)
    except LookupError:
        pass
    return value
