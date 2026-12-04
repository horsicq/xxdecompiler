# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def acquire(value):
 try:
  try:
   if value:
    return use(value)
  except ValueError:
   handle(value)
 finally:
  cleanup(value)
