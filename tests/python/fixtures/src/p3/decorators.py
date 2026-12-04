# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
@outer(1)
@inner
class A(Base,metaclass=Meta):
 "class docs"
 @staticmethod
 def f(x=1):
  return x
