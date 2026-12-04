# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def f(read,emit):
 while True:
  x=read()
  if not x:
   if emit(x):
    emit(None)
   else:
    emit(x)
   break
  emit(x)
 return x
