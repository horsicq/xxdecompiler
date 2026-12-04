# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(x):
 def values():
  if False: yield x
 return values
