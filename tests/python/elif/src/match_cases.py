# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(subject, first, second):
    match subject:
        case [item]:
            if first:
                result = 1
            elif second:
                result = 2
            else:
                result = 3
            tick(result)
        case _:
            if first:
                result = 4
            elif second:
                result = 5
            else:
                result = 6
            tick(result)
    finish(result)
    return result
