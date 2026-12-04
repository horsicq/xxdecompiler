# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(value):
 type Alias[T] = tuple[T, value]
 def inner[U: Alias[int]](arg: U) -> U:
  return arg
 return inner
