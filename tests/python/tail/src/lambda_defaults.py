# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(flag):
 a = lambda x=11: x
 b = lambda x=17: x
 if flag:
  return a
 return b
