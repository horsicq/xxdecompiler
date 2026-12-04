# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  return x()
 except E, e:
  return e
 finally:
  x(3)
