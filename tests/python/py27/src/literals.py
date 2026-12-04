# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original 2.7 byte/unicode and integer constants."""
byte_text = 'ascii'
byte_edges = '\x00\x80\xff\'\\'
wide_text = u'caf\u00e9 \U00010000'
integer_edges = (-2147483648, 2147483647)
long_edges = (0L, 1L, -2147483649L, 0x10000000000000000000000000L)
zeroes = (0.0, -0.0, 0j, -0j)
identifier = 'repeated_identifier'
repeated_identifier = identifier
nested = (1, 1L, 'x', u'x', (False, None))
def membership(value):
    return value in {1L, u'a', -0.0}
