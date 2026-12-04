# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  x()
 except E:
  x(1)
 else:
  x(2)
 finally:
  x(3)
