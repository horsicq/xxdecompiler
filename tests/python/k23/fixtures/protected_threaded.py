# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def first_valid(items, fallback):
    for item in items:
        try:
            value = int(item)
        except ValueError:
            pass
        else:
            fallback = value
    return fallback

def nested_handler(action):
    try:
        try:
            action()
        except KeyError:
            action()
    except IndexError:
        return 1
    return 2
