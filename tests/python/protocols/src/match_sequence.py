# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case [a, *b, c] if a: return b
  case [1, y]: return y
  case []: return 2
  case _: return 0
