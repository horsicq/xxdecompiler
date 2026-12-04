# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if first:
    value = 1
elif second:
    value = 2
elif third:
    value = 3
else:
    value = 4
if outer:
    value = 5
else:
    # This comment is not stored in bytecode and is not emitted.
    if inner:
        value = 6
    else:
        value = 7
    following()
finish(value)
