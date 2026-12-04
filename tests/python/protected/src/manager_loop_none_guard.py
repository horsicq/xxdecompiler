# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(manager, items):
    with manager:
        for item in items:
            if item is not None:
                work(item)
    following()
