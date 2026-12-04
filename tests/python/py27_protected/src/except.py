# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  x()
 except E, e:
  x(e)
 except (A, B):
  x(1)
 except:
  x(2)
 else:
  x(3)
 x(4)
