# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def cells(xs):
 a,(b,c) = xs
 def g():
  return a,b,c
 return g

def cell_chain(xs):
 a = b = xs
 def g():
  return a,b
 return g

def parallel_cells(x,y):
 a,b = x(),y()
 def g():
  return a,b
 return g
