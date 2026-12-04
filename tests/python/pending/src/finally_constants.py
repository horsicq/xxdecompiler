# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def acquire(value):
 try:
  if value:
   return 1
  return 2
 finally:
  cleanup(value)
