# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def integer_history():
    a = 6 * 7
    b = 18 + 5
    c = 31 - 1
    return a, b, c

def nested_history():
    a = (6 * 7) * 2
    b = 2 ** 16 - 20
    return a, b

def long_history():
    a = 1 << 64
    b = 1 << 64
    c = 1L << 128L
    return a, b, c

def repeated_history():
    a = '=' * 20
    b = '=' * 20
    return a, b

def complex_history():
    a = 1 + 2j
    b = 3.0 - 4j
    c = 5j + 6
    return a, b, c
