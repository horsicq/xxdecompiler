# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def loop(xs,obj):
 for a,(obj.x,b) in xs:
  obj(a,b)
 return obj

def comprehension(xs,obj):
 return [a+b for a,(b,obj.x) in xs]

def continue_or(xs):
 for x in xs:
  if x or check(x):
   continue
  use(x)

def continue_negated_and(xs):
 for x in xs:
  if not (x and check(x)):
   continue
  use(x)

def continue_while(x):
 while x:
  if check(x) or other(x):
   continue
  use(x)
