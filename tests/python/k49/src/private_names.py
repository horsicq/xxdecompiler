# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

class ___:
 def __method(self):
  return self

class C:
 @wrapper
 def __method(self):
  return self

class __C:
 def __method(self,x):
  return x
 def __other(self):
  return self.__method(1)

class _Outer:
 class __Inner:
  def __method(self):
   return self
