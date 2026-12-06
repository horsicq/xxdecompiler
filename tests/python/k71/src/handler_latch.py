# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def first_success(items, action):
    result = None
    for item in items:
        try:
            result = action(item)
        except LookupError:
            pass
        else:
            break
    return result
