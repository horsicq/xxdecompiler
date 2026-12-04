# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def acquire(first, second):
 with first as a, second as b:
  return combine(a,b)
