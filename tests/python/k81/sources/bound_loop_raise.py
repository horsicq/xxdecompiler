# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fs, g):
    for f in fs:
        try:
            g(f)
        except Exception as e:
            raise ValueError(f, e)
