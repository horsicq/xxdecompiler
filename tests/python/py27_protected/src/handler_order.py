# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  x()
 except E:
  if x:
   return 1
  x(2)
 except A, e:
  return e
 else:
  if x:
   return 3
  x(4)
 return 5
