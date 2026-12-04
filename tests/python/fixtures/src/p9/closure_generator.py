# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(x):
 def values():
  yield x
 return values
