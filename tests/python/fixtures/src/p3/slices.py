# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(a,b,i):
 x=a[:]
 y=a[i:b]
 z=a[::i]
 a[i:b]=x
 a[1:4:2]=b
 del a[::2]
 return x,y,z
