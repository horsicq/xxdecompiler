# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def identity(values, target):
    for value in values:
        if value is target:
            accept(value)

def membership(values, allowed):
    for value in values:
        if value in allowed:
            accept(value)
