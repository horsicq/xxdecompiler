# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(action):
    first = False
    second = False
    third = False
    try:
        try:
            try:
                action()
            except ValueError:
                second = True
        finally:
            third = True
    finally:
        first = True
    return first, second, third
