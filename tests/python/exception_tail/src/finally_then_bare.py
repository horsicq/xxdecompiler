# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action):
    try:
        action(1)
    finally:
        action(2)
    try:
        action(3)
    except:
        action(4)
