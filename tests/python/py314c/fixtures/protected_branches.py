# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(flag):
    try:
        if flag:
            return left()
        return right()
    except TypeError:
        return None
