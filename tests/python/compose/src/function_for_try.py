# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit():
 for value in values:
  try:
   use(value)
  except ValueError:
   pass
 after()
 return marker
