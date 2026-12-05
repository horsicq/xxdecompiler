# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(text, width):
    try:
        lines = text.split(width)
    except TypeError:
        return None
    else:
        lines.reverse()
        return lines
