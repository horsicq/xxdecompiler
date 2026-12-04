# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  use(x)
 except ValueError as e:
  handle(e)
 else:
  good(x)
 return x
