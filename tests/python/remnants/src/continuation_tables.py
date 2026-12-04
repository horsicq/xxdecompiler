# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def parse_parts(text, first, second):
    try:
        left, right = first(text)
    except ValueError:
        raise ValueError('bad input') from None
    if right:
        try:
            tail = second(right)
        except ValueError:
            raise ValueError('bad tail') from None
    else:
        tail = [0, None]
    return left + tail
