# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    for y in x:
        try:
            y()
        finally:
            y.close()
