# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def f(xs,ys,zs,emit):
 for x in xs:
  if x is ys:
   if x is not zs:
    emit(x)
 return xs
