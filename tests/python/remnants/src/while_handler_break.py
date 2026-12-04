# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def prune(first, second, remove, split):
    while first and second:
        try:
            remove(first)
        except OSError:
            break
        first, second = split(first)
