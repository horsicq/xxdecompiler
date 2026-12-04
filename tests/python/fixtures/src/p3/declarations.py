# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
value=1
def f(x):
 global value
 value+=x
 del value
 y=1
 def g():
  nonlocal y
  y+=x
  del y
 return g
