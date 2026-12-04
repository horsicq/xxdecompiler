# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def acquire(value):
 try:
  use(value)
 finally:
  if value:
   cleanup(value)
