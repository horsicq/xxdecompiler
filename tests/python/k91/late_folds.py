# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K91 fixture: constants the 3.14 compiler folds after code generation (compile only)."""
import sys
CHUNK = 2 ** 18
WINDOW = 128 * 1024
THIRD = 1.0 / 3.0
RULE = '-' * 40
RATIO = (5 ** 0.5 - 1) / 2
PADDING = b'\x00' * 8


def banner(text):
    print('title', text)
    print('=' * 70)
    return text + 2 ** 20


def bounded(value, weight):
    if value >= 1 << 64:
        raise ValueError('too large')
    return 15 / 16 * (1.0 - weight * weight)


def prompt(ask):
    message = "File must be saved\n" + 5 * ' ' + "Save now?"
    return ask(message, 64 * 1024)


def report(stream):
    "Print a framed line."
    print('-' * 40, file=stream)
    print('status', stream, file=stream)
    print('-' * 40, file=stream)


def literals(stream):
    print('status', stream)
    return '----', 65536, 0.5


def first_constant(flag):
    limit = 1 << 20
    return flag, limit


__all__ = ('banner', 'bounded')
