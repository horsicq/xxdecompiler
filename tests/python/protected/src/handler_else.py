# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose():
    try:
        action()
    except LookupError:
        pass
    else:
        success()
    following()
