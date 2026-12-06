# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def marked_result(items, action):
    for item in items:
        try:
            value = action(item)
        except LookupError:
            continue
        if value:
            return action(value)
        pass
    return None
