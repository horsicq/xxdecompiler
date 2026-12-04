# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def caller(f, args, kw):
 return f(1, *args, fixed=2, **kw)
