# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute this module.
def first_result(items):
    for item in items:
        try:
            return item.fetch()
        except KeyError:
            pass
    return None


def first_call(items, fetch):
    for item in items:
        try:
            return fetch(item)
        except (KeyError, ValueError):
            continue
    return None
