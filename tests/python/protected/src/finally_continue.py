# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(items, flag):
    for item in items:
        try:
            if flag:
                continue
            action(item)
        finally:
            if flag:
                cleanup(item)
    following()
