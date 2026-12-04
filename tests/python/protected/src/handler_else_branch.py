# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(flag):
    if flag:
        try:
            action()
        except LookupError:
            pass
        else:
            success()
        following()
    return flag
