# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def poll(action):
    while True:
        try:
            action(11)
        except LookupError:
            break
    return 17


def repeat(flag, action):
    while flag:
        try:
            flag = action(11)
        except:
            flag = False
    return 17


def existing(items, action):
    for item in items:
        try:
            action(item)
        except:
            action(11)
    return 17
