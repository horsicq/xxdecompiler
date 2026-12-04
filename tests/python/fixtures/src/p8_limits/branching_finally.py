# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def run(value):
    try:
        use(value)
    finally:
        if value:
            cleanup(value)
