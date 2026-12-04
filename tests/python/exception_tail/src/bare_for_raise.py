# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def accept(items, action):
    for item in items:
        try:
            action(item)
        except:
            action(None)
            raise
