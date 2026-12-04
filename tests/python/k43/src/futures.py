# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
u'module docstring'
from __future__ import division, absolute_import, print_function, unicode_literals

def literals(a, b):
    b'function docstring'
    print(a, b)
    folded = u'ab' * 8
    return a / b, b'bytes', u'text', -9223372036854775809L, -0.0, 2j, folded
