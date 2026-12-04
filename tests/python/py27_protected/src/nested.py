# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  try:
   x(0)
  except A:
   x(1)
  finally:
   x(2)
 except B, e:
  x(e)
 else:
  x(3)
