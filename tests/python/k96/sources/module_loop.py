# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K96: module and class bodies that end in an infinite loop (dead implicit return).
class Spinner:
    ticks = 0
    while 1:
        pass

def wait_forever():
    while 1:
        pass

try:
    prepare()
except RuntimeError:
    pass
while 1:
    pass
