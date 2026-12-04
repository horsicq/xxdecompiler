# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs,cm):
 for x in xs:
  with cm() as y:
   if x:
    continue
   if y:
    break
   return x
 else:
  cm(1)
