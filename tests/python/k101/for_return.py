# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K101 fixture: a return from an unprotected for loop in a function that has a try statement elsewhere."""
import os


def find_user(names):
    for name in names:
        user = os.environ.get(name)
        if user:
            return user
    try:
        return os.getlogin()
    except OSError:
        return None


def first_match(candidates, test, fallback):
    for item in candidates:
        if test(item):
            return item
    try:
        value = fallback()
    except LookupError:
        value = None
    return value


def lookup_after(table, key, items):
    try:
        return table[key]
    except KeyError:
        pass
    for item in items:
        if item.key == key:
            return item


def lookup_inside(table, key, items):
    try:
        return table[key]
    except KeyError:
        for item in items:
            if item.key == key:
                return item
        raise
