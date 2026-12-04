# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def filtered(items, check):
    return (item
            for item in items
            if check(item))

def nonnull(items):
    return (item
            for item in items
            if item is not None)
