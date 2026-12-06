# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def first_result(items, action):
    for item in items:
        try:
            value = action(item)
        except LookupError:
            continue
        return value
    return None
