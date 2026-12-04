# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Discarded scalar conditionals retain different histories across releases."""


def discard_zero():
    0 if 0 else 0
    return 73


def discard_none():
    None if None else None
    return 74


def discard_positive():
    42 if 42 else 42
    return 75


def discard_string():
    f"kept as an expression"
    return 76
