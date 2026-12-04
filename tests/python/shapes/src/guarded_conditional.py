# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def guarded(value, choose, unavailable):
    if unavailable:
        raise LookupError('not available')
    return value[0] if choose else value[-1]
