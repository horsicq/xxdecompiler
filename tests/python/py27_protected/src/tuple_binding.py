# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(cm):
 with cm() as (a,b):
  cm(a,b)
 try:
  cm()
 except E, (c,d):
  cm(c,d)
