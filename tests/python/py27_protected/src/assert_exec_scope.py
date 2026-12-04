# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(code,g,l,x):
 exec code in g,l
 try:
  assert x
 except E:
  return AssertionError
 return x
def explicit(code,g,l,x):
 global AssertionError
 exec code in g,l
 try:
  assert x
 except E:
  return AssertionError
 return x
