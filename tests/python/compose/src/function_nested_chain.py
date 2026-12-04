# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit():
 if mode == 1:
  try:
   prepare()
  except ValueError:
   pass
 elif mode == 2:
  try:
   try:
    recover()
   except KeyError:
    pass
  except ImportError:
   pass
 else:
  raise RuntimeError('mode')
 after()
 return marker
