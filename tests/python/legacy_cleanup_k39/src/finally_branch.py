# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        if x:
            return 1
        x()
    finally:
        x.close()
