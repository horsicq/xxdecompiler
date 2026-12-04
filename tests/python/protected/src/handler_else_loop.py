# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(items):
    for item in items:
        try:
            action(item)
        except LookupError:
            failed(item)
        else:
            success(item)
        following(item)
