# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def edit(a, b, i):
    a[:, 1] = b
    a[:] += b
    a[i:3] *= b
    return a[1:2, ::2, ...]
