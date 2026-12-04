# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer():
 x=0
 def inner():
  nonlocal x
  x += 1
  return x
 return inner
