# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def f(read,emit):
 while True:
  x=read()
  if not x:
   if emit(x):
    return x
   else:
    raise ValueError(x)
  emit(x)
