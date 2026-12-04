# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def arithmetic(a, b):
    return a + b, a[b]

def decision(a, b):
    if a:
        return b
    return a

def parameters(a, /, b, *args, key=1, **kwargs):
    return a, b, args, key, kwargs
