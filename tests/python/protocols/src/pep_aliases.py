# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
type Number = int | float
type Row[T] = tuple[T, T]
type Function[**P, R] = Callable[P, R]
type Shape[*Ts] = tuple[*Ts]
