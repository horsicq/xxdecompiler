# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def capture(first, second):
    class Record:
        left = first
        right = second
        pair = first, second
    return Record

def shadow(value):
    class Record:
        first = value
        value = 17
    return Record
