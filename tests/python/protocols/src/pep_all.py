# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
type X = list[int]
type A[T, U: int, V: (str, bytes), *Ts, **P] = tuple[T, U]
def f[T, U: int, V: (str, bytes), *Ts, **P](a: T, x=1) -> U:
 return a
class C[T, U: int, V: (str, bytes), *Ts, **P](Base[T]):
 x: T
 def f(self, a: T) -> U:
  return a
