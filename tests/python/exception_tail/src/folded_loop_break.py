# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action):
    while True:
        try:
            action(1)
            break
        except LookupError:
            action(2)
