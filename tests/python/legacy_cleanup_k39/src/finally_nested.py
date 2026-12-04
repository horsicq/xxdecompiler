# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        try:
            x()
        finally:
            x.flush()
    finally:
        x.close()
