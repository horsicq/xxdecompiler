# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs):
 for x in xs:
  try:
   x(0)
  finally:
   if x:
    break
   return x
