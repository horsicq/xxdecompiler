# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(action):
    while True:
        try:
            return action()
        except LookupError:
            continue
