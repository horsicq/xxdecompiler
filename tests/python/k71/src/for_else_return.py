# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def converted_result(items, action, convert):
    for item in items:
        try:
            data = action(item)
        except LookupError:
            pass
        else:
            if data:
                value = convert(data)
            else:
                value = None
            if value is None:
                continue
            return (value, item)
    raise ValueError('no result')
