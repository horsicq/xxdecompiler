# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def values(xs, x, y):
 text = f"%s:%s" % (x,y)
 return (text+str(v) for v in xs)
