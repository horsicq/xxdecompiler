# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit():
 while enabled:
  try:
   if skip():
    continue
   prepare()
  except ValueError:
   break
 after()
 return marker
