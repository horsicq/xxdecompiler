# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action, flag, value):
    try:
        if flag:
            return value
        action()
    except LookupError:
        return None
    return value
