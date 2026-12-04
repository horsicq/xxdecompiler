# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action):
    try:
        action(1)
    finally:
        try:
            action(2)
        except LookupError:
            action(3)
