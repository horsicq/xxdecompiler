# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 try:
  if value:
   raise RuntimeError(value)
 except ValueError:
  pass
 else:
  commit()
 finally:
  cleanup()
 return value
