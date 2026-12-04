# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def cleanup(callable):
    try:
        callable()
    finally:
        return 1
