# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import division, absolute_import, with_statement, print_function, unicode_literals
plain = 'unicode default'
raw = b'\x80\xff'
explicit = u'\u20ac'
def printing(a, b):
    print(a, b, end=' ')
def divided(a, b):
    return a / b
