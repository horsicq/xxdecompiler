# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def bare_handler(action):
    try:
        action()
        return 17
    except:
        return 23
