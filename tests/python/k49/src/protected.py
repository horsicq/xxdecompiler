# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def protected(xs,obj):
 try:
  obj.a,(b,c) = xs
 except E, (a,b):
  obj(a,b)

def protected_manager(xs,obj,cm):
 with cm as (c,d):
  obj.a,(obj.b,e) = xs
  obj(d)
