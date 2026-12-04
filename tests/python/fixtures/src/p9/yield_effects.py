# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def values(f, g):
 yield f()
 x = yield g()
 yield f(x)
