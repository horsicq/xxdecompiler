# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def gather(items):
    found = []
    for item in items:
        try:
            found.append(int(item))
        except ValueError:
            found.append(0)
    return found

def sequential(first, second):
    try:
        first()
    except KeyError:
        second()
    try:
        second()
    except IndexError:
        first()
    return first
