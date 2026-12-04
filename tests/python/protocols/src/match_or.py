# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case (1 | 2 | 3) as n: return n
  case [a, 0] | [0, a]: return a
  case y if y: return y
  case _: return 0
