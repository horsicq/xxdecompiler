# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def f(flag,xs,emit):
 if flag:
  while emit(xs):
   emit(flag)
 else:
  emit(flag)
 return xs
